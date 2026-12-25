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
	var ground := CartoonGround.ground_of(corners)
	assert_eq(ground, _corners("cobble"), "no border at all")
	assert_eq(corners[11 * SIZE + 22], _ids["foundation"], "whether you can pass is still decided by the real corners")


func test_a_building_against_a_wall_takes_the_ground_and_not_the_wall() -> void:
	var corners := _corners("void")
	for y in range(10, 20):
		for x in range(10, 20):
			corners[y * SIZE + x] = _ids["foundation"]
		corners[y * SIZE + 9] = _ids["wall_brick"]
		corners[y * SIZE + 20] = _ids["marble"]
	var ground := CartoonGround.ground_of(corners)
	for x in range(10, 20):
		assert_eq(TerrainData.corner(ground, x, 15), _ids["marble"], "nor the void, if there is anything else")
	assert_eq(TerrainData.corner(ground, 9, 15), _ids["wall_brick"], "the walls stay")
	var image := CartoonGround.corners_image(corners)
	assert_eq(image.get_pixel(15, 15).r8, _ids["marble"])
	assert_eq(image.get_pixel(15, 15).a8, 255, "it still takes the light from around it")


# --- Objects ------------------------------------------------------------------

func test_every_object_of_the_catalogue_has_its_drawing_and_its_frames() -> void:
	for data in JSON.parse_string(FileAccess.get_file_as_string(WorldObjectView.OBJECTS_PATH))["objects"]:
		var paths := WorldObjectView.texture_paths(int(data["id"]))
		if SceneryPuppet.has_card(data["code"]):
			assert_eq(paths, [], "%s is drawn by code" % data["code"])
			continue
		assert_eq(paths.size(), int(data.get("frames", 1)), data["code"])
		for path in paths:
			assert_true(ResourceLoader.exists(path), path)


func test_the_base_of_a_building_is_its_position_and_is_as_wide_as_its_footprint() -> void:
	var inn := _object("build_human_inn", Vector2(20, 12))
	var base: Rect2 = WorldObjectView.base_of("building.human@inn")
	var left := inn.position + (inn._sprite.position + base.position) * inn.scale
	assert_eq(left.x, 16.0 * 32, "8 tiles, centred")
	assert_eq(base.size.x * inn.scale.x, 8.0 * 32)
	assert_almost_eq(left.y + base.size.y * inn.scale.y, 12.0 * 32, 0.01, "up from its position")


func test_what_covers_an_object_counts_that_it_stands() -> void:
	var inn := _object("build_human_inn", Vector2(20, 12))
	assert_almost_eq(inn.covered().size.y, inn.frames[0].get_height() * WorldTilt.UPRIGHT.y, 0.01)
	var oak := _object("tree_oak", Vector2(3, 12))
	assert_almost_eq(oak.covered().end.y, oak.position.y, 0.01)
	assert_gt(oak.covered().size.y, WorldObjectDirector.TALL, "who is behind it has to be seen")
	assert_eq(_object("torch", Vector2(5, 5)).scale, WorldTilt.UPRIGHT)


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


func test_a_tree_in_front_of_the_player_fades_in_one_piece() -> void:
	var oak := _object("tree_oak", Vector2(20, 12))
	var director := _director(Vector2(20, 11))
	director.look()
	for i in 30:
		director.fade(0.1)
	assert_true(oak.puppet.get_parent() is CanvasGroup)
	assert_almost_eq((oak.puppet.get_parent() as CanvasGroup).self_modulate.a, WorldObjectDirector.HIDDEN_ALPHA, 0.01)
	assert_false(oak.puppet.is_processing())
	oak.show_frame(1)  # it has none, and that is all right
	director.player.call().position = Vector2(20, 13) * 32
	director.look()
	for i in 30:
		director.fade(0.1)
	assert_eq(oak.puppet.get_parent(), oak, "whole again")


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
