extends GutTest
## Towns and dungeons on screen (juego-completo, S1, S2 and S6): the ground
## under walls and buildings, the walls with height, the objects of the
## catalogue, what hides the player and the lights.

const SIZE := TerrainData.CORNERS

var _ids := {}


func before_all() -> void:
	for id in TerrainData.ids():
		_ids[TerrainData.code(id)] = id


func _corners(fill: String) -> PackedByteArray:
	var corners := PackedByteArray()
	corners.resize(SIZE * SIZE)
	corners.fill(_ids[fill])
	return corners


func _kind(code: String) -> int:
	for data in JSON.parse_string(FileAccess.get_file_as_string(WorldObjectView.OBJECTS_PATH))["objects"]:
		if data["code"] == code:
			return int(data["id"])
	return 0


func _object(code: String, at: Vector2) -> WorldObjectView:
	var object := WorldObjectView.new()
	object.setup({"kind": _kind(code), "x": at.x, "y": at.y})
	add_child_autofree(object)
	return object


# --- Ground -------------------------------------------------------------------

func test_the_ground_under_a_building_is_the_one_next_to_it() -> void:
	var corners := _corners("cobble")
	for y in range(10, 13):
		for x in range(20, 25):
			corners[y * SIZE + x] = _ids["foundation"]
	var ground := TerrainWalls.ground_of(corners)
	assert_eq(ground, _corners("cobble"), "no border at all")
	assert_eq(corners[11 * SIZE + 22], _ids["foundation"], "whether you can pass is still decided by the real corners")


func test_a_wall_keeps_the_ground_of_each_side() -> void:
	var corners := _corners("grass")
	for y in SIZE:
		corners[y * SIZE + 30] = _ids["wall_stone"]
		for x in range(31, SIZE):
			corners[y * SIZE + x] = _ids["dirt"]
	var ground := TerrainWalls.ground_of(corners)
	assert_eq(TerrainData.corner(ground, 29, 5), _ids["grass"])
	assert_eq(TerrainData.corner(ground, 31, 5), _ids["dirt"])
	assert_true(TerrainData.corner(ground, 30, 5) in [_ids["grass"], _ids["dirt"]])


func test_a_wall_by_the_void_has_the_void_at_one_side_and_the_floor_at_the_other() -> void:
	var corners := _corners("void")
	for y in range(20, 30):
		for x in range(20, 30):
			corners[y * SIZE + x] = _ids["wall_brick"] if x in [20, 29] or y in [20, 29] else _ids["floor_stone"]
	var ground := TerrainWalls.ground_of(corners)
	var tile := func(x: int, y: int) -> Dictionary:
		var four := func(from: PackedByteArray) -> Array:
			return [from[y * SIZE + x], from[y * SIZE + x + 1], from[(y + 1) * SIZE + x], from[(y + 1) * SIZE + x + 1]]
		return TerrainWalls.resolve(four.call(ground), four.call(corners))
	assert_eq(tile.call(19, 25)["ground"], {"terrain": _ids["void"]}, "outside")
	assert_eq(tile.call(20, 25)["ground"], {"terrain": _ids["floor_stone"]}, "inside, up to the wall")
	assert_eq(tile.call(20, 20)["ground"], {"terrain": _ids["floor_stone"]}, "and in its corner")


func test_a_wall_tile_is_a_shape_of_its_own() -> void:
	var wall: int = _ids["wall_stone"]
	var grass: int = _ids["grass"]
	assert_eq(TerrainWalls.resolve([grass, grass, grass, grass], [wall, wall, grass, grass]),
		{"wall": wall, "mask": 3, "ground": {"terrain": grass}})
	assert_eq(TerrainWalls.resolve([grass, grass, grass, grass], [wall, wall, wall, wall]), {"terrain": wall})
	assert_eq(TerrainWalls.resolve([grass, grass, grass, grass], [grass, grass, grass, grass]), {"terrain": grass})


func test_a_wall_has_its_top_and_its_front_over_the_ground() -> void:
	var art := TerrainArt.new()
	var wall: int = _ids["wall_brick"]
	var ground := {"terrain": _ids["grass"]}
	var sheet: Image = art.sheet_for({"wall": wall, "mask": 3, "ground": ground})[0]
	var grass: Image = art._load_art("terrain.grass")
	var front := art._load_art("terrain.w.wall_brick@3")
	assert_eq(sheet.get_pixel(16, 15), front.get_pixel(16, 15), "the front, under the line of the corners")
	assert_eq(front.get_pixel(16, 15).a, 1.0)
	assert_between(front.get_pixel(16, 31).a, 0.1, 0.9, "at its foot, only its shadow over the ground")
	var below: Image = art.sheet_for({"wall": wall, "mask": 12, "ground": ground})[0]
	assert_eq(below.get_pixel(16, 4), grass.get_pixel(16, 4), "the ground behind it")
	assert_ne(below.get_pixel(16, 28), grass.get_pixel(16, 28), "its top")


func test_every_terrain_of_the_places_has_its_picture() -> void:
	var art := TerrainArt.new()
	for id in range(27, 46):
		var frames := int(TerrainData.terrain(id)["frames"])
		assert_eq(art._terrain_frames(id).size(), frames, TerrainData.code(id))
		var first := "terrain.%s%s" % [TerrainData.code(id), "#0" if frames > 1 else ""]
		assert_not_null(art._load_art(first), first)
		if TerrainWalls.is_wall(id):
			for mask in range(1, 15):
				assert_not_null(art._load_art("terrain.w.%s@%d" % [TerrainData.code(id), mask]), TerrainData.code(id))


func test_every_transition_agrees_with_the_order_of_the_layers() -> void:
	for i in TerrainData.pair_count():
		var pair := TerrainData.pair(i)
		var layers := TerrainTileSet.layers_for([_ids[pair["top"]], _ids[pair["bottom"]]])
		assert_eq(layers, [_ids[pair["bottom"]], _ids[pair["top"]]], pair["art"])
		assert_true(TerrainTileSet.LAYER_ORDER.has(pair["top"]) and TerrainTileSet.LAYER_ORDER.has(pair["bottom"]), pair["art"])


# --- Objects ------------------------------------------------------------------

func test_every_object_of_the_catalogue_has_its_drawing_and_its_frames() -> void:
	for data in JSON.parse_string(FileAccess.get_file_as_string(WorldObjectView.OBJECTS_PATH))["objects"]:
		var paths := WorldObjectView.texture_paths(int(data["id"]))
		assert_eq(paths.size(), int(data.get("frames", 1)), data["code"])
		for path in paths:
			assert_true(ResourceLoader.exists(path), path)


func test_the_base_of_a_building_is_its_position_and_fills_its_footprint() -> void:
	var inn := _object("build_human_inn", Vector2(20, 12))
	var base: Rect2 = WorldObjectView.base_of("building.human@inn")
	var on_ground := Rect2(inn.position + inn._sprite.position + base.position, base.size)
	assert_eq(on_ground, Rect2(16 * 32, 7 * 32, 8 * 32, 5 * 32), "8 x 5 tiles, centred, up from its position")


func test_who_is_in_front_is_decided_by_the_base() -> void:
	var inn := _object("build_human_inn", Vector2(20, 12))
	assert_eq(inn.position.y, 12.0 * 32, "the layer sorts by the y of the node")
	assert_lt(inn._sprite.position.y, -5.0 * 32, "it rises over what it occupies")


func test_an_open_gate_is_centred_between_its_towers() -> void:
	var gate := _object("gate_open", Vector2(10, 10))
	assert_eq(gate._sprite.position.x, -48.0)


func test_the_flames_move() -> void:
	var torch := _object("torch", Vector2(5, 5))
	var first := torch._sprite.texture
	torch.show_frame(1)
	assert_ne(torch._sprite.texture, first)
	torch.show_frame(4)
	assert_eq(torch._sprite.texture, first)


func test_objects_are_found_by_place() -> void:
	var near := _object("torch", Vector2(5, 5))
	var far := _object("torch", Vector2(200, 5))
	var found := WorldObjectView.near(Rect2(0, 0, 400, 400))
	assert_true(found.has(near))
	assert_false(found.has(far))
	far.position = Vector2.ZERO  # where it entered is what counts: objects do not move
	remove_child(near)
	assert_false(WorldObjectView.near(Rect2(0, 0, 400, 400)).has(near), "nothing is left behind")
	near.free()


# --- What hides the player, and the lights ------------------------------------

func _director(player_at: Vector2) -> WorldObjectDirector:
	var player := Node2D.new()
	player.position = player_at * 32
	add_child_autofree(player)
	var director := WorldObjectDirector.new()
	director.player = func() -> Node2D: return player
	director.screen = func() -> Rect2: return Rect2(player.position - Vector2(480, 270), Vector2(960, 540))
	add_child_autofree(director)
	director.set_process(false)
	return director


func test_a_building_in_front_of_the_player_lets_him_be_seen() -> void:
	var inn := _object("build_human_inn", Vector2(20, 12))
	var other := _object("build_human_inn", Vector2(32, 12))
	var director := _director(Vector2(20, 6.5))
	director.look()
	for i in 30:
		director.fade(0.1)
	assert_almost_eq(inn._sprite.self_modulate.a, WorldObjectDirector.HIDDEN_ALPHA, 0.01)
	assert_eq(other._sprite.self_modulate.a, 1.0)
	director.player.call().position = Vector2(20, 13) * 32
	director.look()
	for i in 30:
		director.fade(0.1)
	assert_eq(inn._sprite.self_modulate.a, 1.0, "in front of it, it is whole again")


func test_lights_only_shine_in_the_dark() -> void:
	_object("torch", Vector2(20, 12))
	var director := _director(Vector2(20, 13))
	director.look()
	director.shine(1.0)
	assert_eq(director.lights_on(), 0, "by day")
	var night := CanvasModulate.new()
	night.color = Color(0.3, 0.3, 0.5)
	add_child_autofree(night)
	director.find_night()
	director.look()
	director.shine(1.0)
	assert_eq(director.lights_on(), 1)
	assert_almost_eq(director.light_of(0).texture_scale * WorldObjectDirector.LIGHT_PIXELS, 5.0 * 32 * 2, 0.5, "5 tiles around")


func test_there_is_a_limit_of_lights_and_the_nearest_win() -> void:
	var night := CanvasModulate.new()
	night.color = Color(0.2, 0.2, 0.3)
	add_child_autofree(night)
	for i in 30:
		_object("torch", Vector2(10 + i, 12))
	_object("torch", Vector2(90, 12))
	var director := _director(Vector2(12, 13))
	director.find_night()
	director.look()
	director.shine(1.0)
	assert_eq(director.lights_on(), WorldObjectDirector.MAX_LIGHTS)
	for i in director.lights_on():
		assert_lt(director.light_of(i).position.x, 29.0 * 32)
