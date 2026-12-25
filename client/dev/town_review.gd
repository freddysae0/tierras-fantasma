extends Node2D
## A whole city as the player sees it: the plan that the server uses, with its
## ground, buildings, furniture, neighbours and lights. Saves pictures by day
## and by night, says how long a frame takes and leaves:
## res://dev/town_review.tscn -- --mute --shots=folder
## TF_CITY=elf,orc chooses the cities (city_human by default).

const PLANS := "res://../server/data/s22_worldgen/structures"
const NIGHT := Color("4a4f8a")
const RACES := ["human", "dwarf", "elf", "gnome", "orc", "troll", "goblin", "undead"]
const MEASURED_FRAMES := 120

var _camera := Camera2D.new()
var _art := TerrainArt.new()
var _shadows := CanvasGroup.new()
var _standing := Node2D.new()
var _night := CanvasModulate.new()
var _town: Node2D
var _rows: Array
var _legend: Dictionary
var _kinds := {}  # code -> id


func _ready() -> void:
	_art.in_background = false
	DisplayServer.window_set_vsync_mode(DisplayServer.VSYNC_DISABLED)
	for data: Dictionary in JSON.parse_string(FileAccess.get_file_as_string(WorldObjectView.OBJECTS_PATH))["objects"]:
		_kinds[data["code"]] = int(data["id"])
	add_child(_camera)
	add_child(_night)
	var cities := OS.get_environment("TF_CITY").split(",", false)
	for city: String in (cities if not cities.is_empty() else PackedStringArray(["human"])):
		await _show_city(city)
	_art.finish()
	get_tree().quit()


func _show_city(city: String) -> void:
	var path := ProjectSettings.globalize_path(PLANS).simplify_path().path_join("city_%s.json" % city)
	var plan: Dictionary = JSON.parse_string(FileAccess.get_file_as_string(path))
	_rows = plan["rows"]
	_legend = plan["legend"]
	_new_town()
	var objects := _objects_of(plan)
	for cy in ceili(_rows.size() / float(TerrainData.CHUNK_SIZE)):
		for cx in ceili(String(_rows[0]).length() / float(TerrainData.CHUNK_SIZE)):
			_add_chunk(Vector2i(cx, cy), objects)
	for mark: String in plan["marks"]:
		var at: Array = plan["marks"][mark]
		_add_neighbour(Vector2(at[0], at[1]), RACES.find(city) + 1)
	var plaza: Array = plan["marks"]["plaza"]
	var inn: Array = plan["marks"].get("inn", plaza)
	_camera.position = Vector2(plaza[0], plaza[1]) * TerrainData.TILE_PIXELS
	var director := WorldObjectDirector.new()
	director.player = func() -> Node2D: return null
	director.screen = _screen
	_town.add_child(director)
	await _shoot("town_%s_day" % city, 0.62, Color.WHITE)
	await _shoot("town_%s_night" % city, 0.62, NIGHT)
	_camera.position = Vector2(inn[0], inn[1]) * TerrainData.TILE_PIXELS
	await _shoot("town_%s_inn" % city, 1.0, Color.WHITE)  # as when playing


func _new_town() -> void:
	if _town != null:
		_town.free()
	_town = Node2D.new()
	_shadows = CanvasGroup.new()
	_shadows.self_modulate.a = 0.3
	_shadows.z_index = 1
	_standing = Node2D.new()
	_standing.y_sort_enabled = true
	_standing.z_index = 2
	add_child(_town)
	_town.add_child(_shadows)
	_town.add_child(_standing)


func _screen() -> Rect2:
	var size := get_viewport_rect().size / _camera.zoom
	return Rect2(_camera.position - size / 2.0, size)


func _shoot(file: String, zoom: float, light: Color) -> void:
	_camera.zoom = Vector2(zoom, zoom * WorldTilt.GROUND)
	WorldTilt.look_from(_camera.position)
	_night.color = light
	_art.ground.set_light(light)
	await get_tree().create_timer(1.0).timeout  # the lamps come on little by little
	var start := Time.get_ticks_usec()
	for i in MEASURED_FRAMES:
		await get_tree().process_frame
	var frame_ms := (Time.get_ticks_usec() - start) / 1000.0 / MEASURED_FRAMES
	await RenderingServer.frame_post_draw
	print("%s: %.1f ms per frame (%.0f FPS)" % [file, frame_ms, 1000.0 / frame_ms])
	get_viewport().get_texture().get_image().save_png(Game.args.shots_directory.path_join(file + ".png"))


## What the plan puts on the ground: its letters with an object and its list.
func _objects_of(plan: Dictionary) -> Array:
	var objects := []
	for y in _rows.size():
		var row: String = _rows[y]
		for x in row.length():
			var code: String = _legend.get(row[x], {}).get("object", "")
			if code != "":
				objects.append({"kind": _kinds[code], "x": x, "y": y})
	for object: Dictionary in plan.get("objects", []):
		objects.append({"kind": _kinds[object["object"]], "x": object["x"], "y": object["y"]})
	return objects


func _add_chunk(place: Vector2i, objects: Array) -> void:
	var first := place * TerrainData.CHUNK_SIZE
	var area := Rect2(first, Vector2i.ONE * TerrainData.CHUNK_SIZE)
	var corners := PackedByteArray()
	for y in TerrainData.CORNERS:
		for x in TerrainData.CORNERS:
			corners.append(_terrain_at(first + Vector2i(x, y)))
	var chunk := ChunkView.new()
	chunk.setup({"map_id": 1, "cx": place.x, "cy": place.y, "version": 1, "decal_seed": place.x + 7, "corners": corners,
		"objects": objects.filter(func(o: Dictionary) -> bool: return area.has_point(Vector2(o["x"], o["y"])))}, _art, _standing, _shadows)
	_town.add_child(chunk)
	while not chunk.build_step():
		pass


func _terrain_at(at: Vector2i) -> int:
	var row: String = _rows[at.y] if at.y < _rows.size() else ""
	var code: String = _legend.get(row[at.x], {}).get("terrain", "grass") if at.x < row.length() else "grass"
	for id: int in TerrainData.ids():
		if TerrainData.code(id) == code:
			return id
	return 0


func _add_neighbour(at: Vector2, race: int) -> void:
	var body := Node2D.new()
	body.position = at * TerrainData.TILE_PIXELS
	body.scale = WorldTilt.UPRIGHT
	var puppet := CharacterPuppet.new()
	puppet.setup(race, {"class_id": 1 + _standing.get_child_count() % 10, "hair_style": _standing.get_child_count() % 6})
	body.add_child(puppet)
	_standing.add_child(body)
	puppet.cast_shadow_in(_shadows, body)
