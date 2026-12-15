class_name WorldView
extends Node2D
## Everything drawn in the world: terrain chunks, then one y-sorted layer with
## fixed objects and entities (so characters pass behind trees), and the
## camera following the local player.

## Milliseconds per frame we allow for building chunks and entities. The heavy
## work (composing tiles, reading textures) is done in other threads.
const BUILD_BUDGET_MS := 2.0
## The same until the first chunks are complete: there is nothing to play yet.
const ENTRY_BUDGET_MS := 6.0
## The local time of a server tick is learnt from when its positions arrive:
## how much each new one corrects it, and from how far off it starts again.
const CLOCK_SMOOTHING := 0.05
const CLOCK_RESET_MS := 500.0

var terrain_art := TerrainArt.new()
var terrain_root := Node2D.new()
var entities := Node2D.new()
var camera := Camera2D.new()
var _entered := false
var chunks := {}  # "cx:cy" -> ChunkView
var views := {}  # guid -> EntityView
var map_id := 0
var last_build_ms := 0.0
## Unit under the mouse and our target: their names always show, with title.
var hovered_guid := 0
var target_guid := 0

var _build_queue: Array[ChunkView] = []
var _textures := TextureQueue.new()
var _clock_offset := INF  # local msec of server tick 0


func _ready() -> void:
	# Read the data files now, while the loading message shows.
	TerrainData.data()
	WorldObjectView.object_data(0)
	WorldObjectView.assets_manifest()
	LpcCharacter.manifest()
	terrain_root.name = "Terrain"
	add_child(terrain_root)
	entities.name = "Entities"
	entities.y_sort_enabled = true
	add_child(entities)
	camera.name = "Camera"
	camera.position_smoothing_enabled = false


## Whether the heavy work is done in other threads (see TerrainArt).
func set_in_background(on: bool) -> void:
	terrain_art.in_background = on
	_textures.in_background = on


func _exit_tree() -> void:
	terrain_art.finish()
	_textures.finish()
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
	view.setup(fields, terrain_art, entities)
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
## (shared/data/terrain.json). Used for the swimming look and, with rules v2,
## for the speed.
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


func chunk_built_at(tiles: Vector2) -> bool:
	var size := TerrainData.CHUNK_SIZE
	var view: ChunkView = chunks.get("%d:%d" % [floori(tiles.x / size), floori(tiles.y / size)])
	return view != null and view.built


func create_entity(fields: Dictionary, local: bool) -> EntityView:
	destroy_entity(fields["guid"])
	var view := EntityView.new()
	view.setup(fields, local, not local)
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


func _process(_delta: float) -> void:
	for guid in views:
		var e: EntityView = views[guid]
		if e.fields["type"] != Opcodes.ObjectType.OBJECT_GAMEOBJECT:
			var p := e.tile_position()
			e.set_swimming(is_water(floori(p.x), floori(p.y)))
	_place_names()
	var start := Time.get_ticks_usec()
	var budget := start + int((BUILD_BUDGET_MS if _entered else ENTRY_BUDGET_MS) * 1000)
	terrain_art.collect(budget)
	_textures.collect()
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


## Puts on the art of the entities that have just come into sight.
func _put_art_on(budget: int) -> void:
	for guid in views:
		var e: EntityView = views[guid]
		if e.needs_art():
			if Time.get_ticks_usec() >= budget or not _textures.prepare(e.art_paths()):
				return
			e.put_art_on()
	_textures.release()


## One name per place: the hovered and targeted ones first, then by distance
## to the centre of the screen; a name that would overlap one already shown
## is hidden until we get closer (a crowded square stays readable).
func _place_names() -> void:
	var order := []
	for guid in views:
		var e: EntityView = views[guid]
		e.highlighted = guid == hovered_guid or guid == target_guid
		if not e.wants_label():
			e.set_label_visible(false)
			continue
		var rank := -1.0 if e.highlighted else e.position.distance_squared_to(camera.get_screen_center_position())
		order.append([rank, e])
	order.sort_custom(func(a: Array, b: Array) -> bool: return a[0] < b[0])
	var shown: Array[Rect2] = []
	for entry in order:
		var e: EntityView = entry[1]
		var rect := e.label_rect().grow(1.0)
		var free := true
		for other in shown:
			if other.intersects(rect):
				free = false
				break
		e.set_label_visible(free or e.highlighted)
		if free or e.highlighted:
			shown.append(rect)
