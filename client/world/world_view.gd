class_name WorldView
extends Node2D
## Everything drawn in the world: terrain chunks, the shadows on them, then one
## y-sorted layer with fixed objects and entities (so characters pass behind
## trees), and the camera following the local player.

## Milliseconds per frame we allow for building chunks and entities. The heavy
## work (composing tiles, reading textures) is done in other threads.
const BUILD_BUDGET_MS := 2.0
## The same until the first chunks are complete: there is nothing to play yet.
const ENTRY_BUDGET_MS := 6.0
## The local time of a server tick is learnt from when its positions arrive:
## how much each new one corrects it, and from how far off it starts again.
const SHADOW_OPACITY := 0.3
const CLOCK_SMOOTHING := 0.05
const CLOCK_RESET_MS := 500.0
## Units looked after in each frame, more or less (names, water).
const UNITS_PER_TURN := 40

var terrain_art := TerrainArt.new()
var terrain_root := Node2D.new()
var entities := Node2D.new()
## All the shadows as one drawing: where two cross it does not get darker.
var shadows := CanvasGroup.new()
var lights := UnitLights.new()
var director := WorldObjectDirector.new()
var camera := MouseCamera.new()
## What each one looks at, of all that happens near it.
var attention := Attention.new()
var _entered := false
var chunks := {}  # "cx:cy" -> ChunkView
var views := {}  # guid -> EntityView
var map_id := 0
var last_build_ms := 0.0
## Unit under the mouse and our target: their names always show, with title.
var hovered_guid := 0
var target_guid := 0
## Where the messages of the interface are on screen, and where they come out
## (ErrorText): names and combat texts keep away from there.
var notices := Rect2()
var usual_notices := Rect2()

var _build_queue: Array[ChunkView] = []
## What the camera looks at. The camera itself does not know until later in
## the frame that we have moved.
var _eye := Vector2.ZERO
var _clock_offset := INF  # local msec of server tick 0


func _ready() -> void:
	# Read the data files now, while the loading message shows.
	TerrainData.data()
	WorldObjectView.object_data(0)
	WorldObjectView.assets_manifest()
	CharacterPuppet.data()
	CreaturePuppet.cards()
	terrain_root.name = "Terrain"
	add_child(terrain_root)
	shadows.name = "Shadows"
	shadows.self_modulate = Color(PuppetPen.INK, SHADOW_OPACITY)
	add_child(shadows)
	entities.name = "Entities"
	entities.y_sort_enabled = true
	add_child(entities)
	director.name = "ObjectDirector"
	director.player = func() -> Node2D: return camera.get_parent() as Node2D
	director.screen = _seen
	add_child(director)
	add_child(lights)
	add_child(SunVeil.new())


## Whether the heavy work is done in other threads (see TerrainArt).
func set_in_background(on: bool) -> void:
	terrain_art.in_background = on


func _exit_tree() -> void:
	terrain_art.finish()
	if camera.get_parent() == null:
		camera.free()  # we leave before our character arrived


## Adds a chunk, or does nothing if it is already loaded with that version.
## (The server announces the chunks around the player every time they change
## chunk; rebuilding the ones already on screen made "loading" flash.)
func add_chunk(fields: Dictionary) -> void:
	var key := "%d:%d" % [fields["cx"], fields["cy"]]
	if chunks.has(key):
		if chunks[key].version == fields["version"]:
			return
		_build_queue.erase(chunks[key])
		chunks[key].free_with_objects()
	var view := ChunkView.new()
	view.setup(fields, terrain_art, entities, shadows)
	terrain_root.add_child(view)
	chunks[key] = view
	_build_queue.append(view)


## Removes the chunks the server no longer announces (far away).
func keep_only(new_map: int, wanted: Array) -> void:
	var keep := {}
	for c in wanted:
		keep["%d:%d" % [c["cx"], c["cy"]]] = true
	for key in chunks.keys():
		if new_map != map_id or not keep.has(key):
			_build_queue.erase(chunks[key])
			chunks[key].free_with_objects()
			chunks.erase(key)
	map_id = new_map


## A tile is walkable only if its chunk is loaded and its corners say so:
## the client never walks into the unknown.
func is_walkable(tx: int, ty: int) -> bool:
	var size := TerrainData.CHUNK_SIZE
	var cx := floori(float(tx) / size)
	var cy := floori(float(ty) / size)
	var view: ChunkView = chunks.get("%d:%d" % [cx, cy])
	return view != null and view.is_walkable_local(tx - cx * size, ty - cy * size)


func has_chunk(cx: int, cy: int, chunk_version: int) -> bool:
	var view: ChunkView = chunks.get("%d:%d" % [cx, cy])
	return view != null and view.version == chunk_version


## Water under the feet: all four corners of the tile are "swim" terrains
## (shared/data/terrain.json). This is the rule of the server, for the speed;
## what is drawn goes by water_at().
func is_water(tx: int, ty: int) -> bool:
	var size := TerrainData.CHUNK_SIZE
	var cx := floori(float(tx) / size)
	var cy := floori(float(ty) / size)
	var view: ChunkView = chunks.get("%d:%d" % [cx, cy])
	if view == null:
		return false
	var lx := tx - cx * size
	var ly := ty - cy * size
	for c in [TerrainData.corner(view.corners, lx, ly), TerrainData.corner(view.corners, lx + 1, ly),
			TerrainData.corner(view.corners, lx, ly + 1), TerrainData.corner(view.corners, lx + 1, ly + 1)]:
		if not TerrainData.is_swim(c):
			return false
	return true


## How much water there is at a point: 0 on land, 1 where you swim. The shore is
## drawn at 0.5 of this same mix of the corners, give or take the ragged edge,
## so the tiles of the shore are land for the server but show water in part.
func water_at(tiles: Vector2) -> float:
	var size := TerrainData.CHUNK_SIZE
	var chunk := (tiles / size).floor()
	var view: ChunkView = chunks.get("%d:%d" % [chunk.x, chunk.y])
	if view == null:
		return 0.0
	var local := tiles - chunk * size
	var x := floori(local.x)
	var y := floori(local.y)
	var water := func(cx: int, cy: int) -> float: return float(TerrainData.is_swim(TerrainData.corner(view.corners, cx, cy)))
	return lerpf(lerpf(water.call(x, y), water.call(x + 1, y), local.x - x),
		lerpf(water.call(x, y + 1), water.call(x + 1, y + 1), local.x - x), local.y - y)


func chunk_built_at(tiles: Vector2) -> bool:
	var size := TerrainData.CHUNK_SIZE
	var view: ChunkView = chunks.get("%d:%d" % [floori(tiles.x / size), floori(tiles.y / size)])
	return view != null and view.built


func create_entity(fields: Dictionary, local: bool) -> EntityView:
	destroy_entity(fields["guid"])
	var view := EntityView.new()
	view.setup(fields, local, not local)
	view.water_at = water_at
	view.cast_shadow_in(shadows)
	entities.add_child(view)
	views[fields["guid"]] = view
	if local:
		if camera.get_parent() != null:
			camera.get_parent().remove_child(camera)
		view.add_child(camera)
		camera.make_current()
	return view


func destroy_entity(guid: int) -> void:
	if views.has(guid):
		var view: EntityView = views[guid]
		if camera.get_parent() == view:
			view.remove_child(camera)
			add_child(camera)
		view.queue_free()
		views.erase(guid)


func move_entity(fields: Dictionary) -> void:
	var view: EntityView = views.get(fields["guid"])
	if view != null and not view.is_local:
		var tick: int = fields["server_tick"]
		view.push_snapshot(fields["x"], fields["y"], fields["facing"], tick, _local_time(tick))


## When a server tick happened, in our clock. Using this instead of the arrival
## time, positions that arrive together are still drawn one after the other.
func _local_time(server_tick: int) -> float:
	var ideal := server_tick * EntityView.TICK_MS
	var arrived := Time.get_ticks_usec() / 1000.0 - ideal
	if absf(arrived - _clock_offset) > CLOCK_RESET_MS:
		_clock_offset = arrived
	else:
		_clock_offset = lerpf(_clock_offset, arrived, CLOCK_SMOOTHING)
	return ideal + _clock_offset


func pending_chunks() -> int:
	return _build_queue.size()


## Entities still waiting for their art to be put on.
func pending_entities() -> int:
	return views.values().filter(func(e: EntityView) -> bool: return e.needs_art()).size()


func _process(delta: float) -> void:
	_eye = camera.advance(delta)
	WorldTilt.look_from(_eye)
	_put_in_water()
	_place_names()
	attention.advance(delta, views, target_guid)
	var start := Time.get_ticks_usec()
	var budget := start + int((BUILD_BUDGET_MS if _entered else ENTRY_BUDGET_MS) * 1000)
	terrain_art.ground.set_light(director.world_light())
	terrain_art.collect(budget)
	_put_art_on(budget)
	# The first chunk that is ready: one still being prepared does not block the rest.
	var i := 0
	while i < _build_queue.size() and Time.get_ticks_usec() < budget:
		if not _build_queue[i].can_build():
			i += 1
		elif _build_queue[i].build_step():
			_build_queue.remove_at(i)
	_entered = _entered or (_build_queue.is_empty() and not chunks.is_empty())
	last_build_ms = (Time.get_ticks_usec() - start) / 1000.0


## In a crowd, what is not noticed a few frames later is done by turns: this
## is how many frames a whole round takes (1 when there are few units).
func _turns() -> int:
	return 1 + views.size() / UNITS_PER_TURN


## Only the look: whoever has drawn water under the feet is in it.
func _put_in_water() -> void:
	var turns := _turns()
	var i := Engine.get_process_frames() % turns
	for guid in views:
		i += 1
		if i % turns != 0:
			continue
		var e: EntityView = views[guid]
		if e.fields["type"] != Opcodes.ObjectType.OBJECT_GAMEOBJECT:
			e.on_board = e.ship == null and _on_a_ship(e)
			e.set_water(0.0 if e.on_board or e.ship != null else water_at(e.tile_position()))


func _on_a_ship(e: EntityView) -> bool:
	for ship: EntityView in views.values().filter(func(v: EntityView) -> bool: return v.ship != null):
		if ShipView.carries(ship.tile_position(), e.tile_position()):
			return true
	return false


## Puts on the art of the entities that have just come into sight.
func _put_art_on(budget: int) -> void:
	for guid in views:
		var e: EntityView = views[guid]
		if e.needs_art():
			if Time.get_ticks_usec() >= budget:
				return
			e.put_art_on()


## Lights of the units, names over the heads and numbers of the fight, each in a free place.
func _place_names() -> void:
	var screen := _seen()
	lights.shine(views, screen, director.darkness())
	if Engine.get_process_frames() % _turns() != 0:
		return  # they go with their owners meanwhile
	NamePlacer.place(views, hovered_guid, target_guid, screen, get_tree().get_nodes_in_group(FloatingText.GROUP),
		_in_world(notices, screen), _in_world(usual_notices, screen))


## What the screen shows, in pixels of the world.
func _seen() -> Rect2:
	var seen := get_viewport_rect().size / camera.zoom
	return Rect2(_eye - seen / 2.0, seen)


## Something on screen, in pixels of the world; a bit bigger, because whoever
## is walking moves again before the frame is drawn.
func _in_world(on_screen: Rect2, screen: Rect2) -> Rect2:
	if not on_screen.has_area():
		return Rect2()
	return Rect2(screen.position + on_screen.position / camera.zoom, on_screen.size / camera.zoom).grow(3.0)
