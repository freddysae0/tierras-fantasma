class_name WorldView
extends Node2D
## Everything drawn in the world: terrain chunks, then one y-sorted layer with
## fixed objects and entities (so characters pass behind trees), and the
## camera following the local player.

## Milliseconds per frame we allow for filling chunk terrain.
const BUILD_BUDGET_MS := 2.0

var tileset := TerrainTileSet.new()
var terrain_root := Node2D.new()
var entities := Node2D.new()
var camera := Camera2D.new()
var chunks := {}  # "cx:cy" -> ChunkView
var views := {}  # guid -> EntityView
var map_id := 0
var last_build_ms := 0.0
## Unit under the mouse and our target: their names always show, with title.
var hovered_guid := 0
var target_guid := 0

var _build_queue: Array[ChunkView] = []


func _ready() -> void:
	terrain_root.name = "Terrain"
	add_child(terrain_root)
	entities.name = "Entities"
	entities.y_sort_enabled = true
	add_child(entities)
	camera.name = "Camera"
	camera.position_smoothing_enabled = false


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
	view.setup(fields, tileset)
	terrain_root.add_child(view)
	for o in fields["objects"]:
		var object := WorldObjectView.new()
		object.setup(o)
		entities.add_child(object)
		view.objects.append(object)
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
	view.setup(fields, local)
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
		view.push_snapshot(fields["x"], fields["y"], fields["facing"])


func pending_chunks() -> int:
	return _build_queue.size()


func _process(_delta: float) -> void:
	for guid in views:
		var e: EntityView = views[guid]
		if e.fields["type"] != Opcodes.ObjectType.OBJECT_GAMEOBJECT:
			var p := e.tile_position()
			e.set_swimming(is_water(floori(p.x), floori(p.y)))
	_place_names()
	var start := Time.get_ticks_usec()
	while not _build_queue.is_empty() and (Time.get_ticks_usec() - start) / 1000.0 < BUILD_BUDGET_MS:
		if _build_queue[0].build_step():
			_build_queue.pop_front()
	last_build_ms = (Time.get_ticks_usec() - start) / 1000.0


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
