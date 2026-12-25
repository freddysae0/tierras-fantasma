extends GutTest
## The cartoon ground, nature and gathering nodes (odd/tasks/estilo-cartoon.md,
## S1 and S5): everything has its drawing, and the chunks fit together.

const NATURE := [1, 2, 3, 4, 5, 6, 7, 8, 9]  # kinds of shared/data/world_objects.json
const NO_NODE_TYPE := 9999

var art: TerrainArt
var objects: Node2D
var shadows: Node2D


func before_each() -> void:
	art = TerrainArt.new()
	art.in_background = false
	objects = Node2D.new()
	shadows = Node2D.new()
	add_child_autofree(objects)
	add_child_autofree(shadows)


func _id(code: String) -> int:
	return TerrainData.ids().filter(func(id: int) -> bool: return TerrainData.code(id) == code)[0]


## The terrain of a corner of a made-up world with all of them.
func _terrain_at(x: int, y: int) -> int:
	var ids := TerrainData.ids()
	return ids[posmod(floori(x / 9.0) * 7 + floori(y / 9.0) * 3, ids.size())]


func _chunk_fields(cx: int, cy: int, placed: Array = []) -> Dictionary:
	var corners := PackedByteArray()
	for y in TerrainData.CORNERS:
		for x in TerrainData.CORNERS:
			corners.append(_terrain_at(cx * TerrainData.CHUNK_SIZE + x, cy * TerrainData.CHUNK_SIZE + y))
	return {"map_id": 1, "cx": cx, "cy": cy, "version": 1, "decal_seed": 5, "corners": corners, "objects": placed}


func _chunk(fields: Dictionary, shadow_layer: Node = null) -> ChunkView:
	var view := ChunkView.new()
	view.setup(fields, art, objects, shadow_layer)
	add_child_autofree(view)
	return view


func _build(view: ChunkView) -> void:
	while not view.build_step():
		pass


# --- The palette --------------------------------------------------------------

func test_every_terrain_has_its_colour_and_its_kind() -> void:
	var listed: Dictionary = CartoonGround.cards()["terrains"]
	var palette := CartoonGround.palette()
	for id: int in TerrainData.ids():
		var code := TerrainData.code(id)
		assert_has(listed, code)
		var card: Dictionary = listed.get(code, {})
		assert_has(CartoonGround.Kind, String(card.get("kind", "")).to_upper(), code)
		for field in ["color", "spot", "edge"]:
			assert_true(not card.has(field) or String(card[field]).is_valid_html_color(), "%s of %s" % [field, code])
		var look := CartoonGround.look(id)
		assert_eq(palette.get_pixel(id, 0).a8, look["kind"], code)
		assert_eq(Color(palette.get_pixel(id, 0), 1.0).to_html(), Color(look["color"]).to_html(), code)
		assert_ne(look["edge"], look["color"], "%s has a rim" % code)


func test_the_lava_keeps_its_light_at_night() -> void:
	assert_true(CartoonGround.look(_id("lava"))["glows"])
	assert_false(CartoonGround.look(_id("ink"))["glows"])
	assert_almost_eq(CartoonGround.palette().get_pixel(_id("lava"), 2).a, CartoonGround.GLOWS, 0.01)
	assert_eq(CartoonGround.palette().get_pixel(_id("ink"), 2).a, 0.0)
	var world := WorldView.new()
	add_child_autofree(world)
	var night := CanvasModulate.new()
	night.color = Color(0.5, 0.25, 0.75)
	world.add_child(night)
	world.director.find_night()
	world._process(0.016)
	assert_eq(world.terrain_art.ground.material.get_shader_parameter("night"), Vector3(0.5, 0.25, 0.75))


func test_only_what_you_swim_in_is_drawn_as_water() -> void:
	for id: int in TerrainData.ids():
		assert_eq(CartoonGround.look(id)["kind"] == CartoonGround.Kind.WATER, TerrainData.is_swim(id), TerrainData.code(id))
		assert_eq(CartoonGround.look(id)["kind"] == CartoonGround.Kind.WALL, TerrainData.code(id).begins_with("wall_"), TerrainData.code(id))


func test_the_shader_knows_the_same_kinds() -> void:
	var find := RegEx.create_from_string("const int ([A-Z]+) = (\\d+);")
	var found := find.search_all(CartoonGround.SHADER.code)
	assert_eq(found.size(), CartoonGround.Kind.size() - 1, "all but GROUND")
	for line in found:
		assert_eq(CartoonGround.Kind.get(line.get_string(1)), line.get_string(2).to_int(), line.get_string(1))


## WorldView.water_at() is the plain mix; the shader rounds it and adds waves.
func test_the_drawn_shore_is_never_far_from_the_real_one() -> void:
	var furthest := 0.0
	for mask in 16:
		for y in 33:
			for x in 33:
				var t := Vector2(x, y) / 32.0
				var smooth_t := t * t * (Vector2(3, 3) - 2.0 * t)
				var plain := _mix(mask, t)
				var drawn := _mix(mask, t.lerp(smooth_t, CartoonGround.SHORE_ROUNDING))
				var waves := CartoonGround.EDGE_WOBBLE * (1.0 - absf(2.0 * drawn - 1.0))
				if absf(drawn - 0.5) <= waves:  # the edge can be here
					furthest = maxf(furthest, absf(plain - 0.5))
	assert_gt(furthest, 0.05)
	assert_lt(furthest, CartoonGround.SHORE_MARGIN)


func _mix(mask: int, t: Vector2) -> float:
	var up := lerpf(float(mask & 1), float(mask >> 1 & 1), t.x)
	var down := lerpf(float(mask >> 2 & 1), float(mask >> 3 & 1), t.x)
	return lerpf(up, down, t.y)


# --- The chunks ---------------------------------------------------------------

func test_neighbours_give_the_same_colour_to_the_corners_they_share() -> void:
	for places: Array in [[Vector2i(0, 0), Vector2i(1, 0)], [Vector2i(-1, -1), Vector2i(-1, 0)], [Vector2i(5, 2), Vector2i(6, 2)]]:
		var way: Vector2i = places[1] - places[0]
		var seen := []  # the colours of the shared line, as each chunk leaves them
		for place: Vector2i in places:
			_build(_chunk(_chunk_fields(place.x, place.y)))
			var line := []
			for i in TerrainData.CORNERS:
				var at: Vector2i = places[1] * TerrainData.CHUNK_SIZE + Vector2i(way.y, way.x) * i
				if _terrain_at(at.x, at.y) == _id("foundation"):
					continue  # it takes the ground next to it, that of the last chunk to arrive
				var texel := art.ground.texel(at.x, at.y)
				assert_eq(texel.r8, _terrain_at(at.x, at.y))
				line.append(CartoonGround.palette().get_pixel(texel.r8, 0))
			seen.append(line)
		assert_eq(seen[0], seen[1], str(places))


func test_a_chunk_does_not_touch_the_corners_of_the_others() -> void:
	_build(_chunk(_chunk_fields(1, 1)))
	_build(_chunk(_chunk_fields(3, 1)))  # as far as a wide view goes
	_build(_chunk(_chunk_fields(5, 1)))
	for x in range(64, 129):
		for y in [64, 100, 128]:
			if _terrain_at(x, y) != _id("foundation"):
				assert_eq(art.ground.texel(x, y).r8, _terrain_at(x, y))


func test_the_steps_of_a_chunk_fit_in_the_time_of_a_frame() -> void:
	var placed := []
	for i in 200:
		placed.append({"kind": 1 + i % 9, "x": fmod(i * 7.3, 64.0), "y": fmod(i * 3.1, 64.0)})
	var fastest: Array[int] = []  # the computer can be busy: of each step, its best try
	for attempt in 5:
		var view := _chunk(_chunk_fields(0, 0, placed), shadows)
		var step := 0
		var done := false
		while not done:
			var start := Time.get_ticks_usec()
			done = view.build_step()
			var spent := Time.get_ticks_usec() - start
			if step == fastest.size():
				fastest.append(spent)
			fastest[step] = mini(fastest[step], spent)
			step += 1
		assert_true(view.built)
		assert_eq(view.objects.size(), placed.size())
	var slowest: float = fastest.max() / 1000.0
	gut.p("slowest step: %.2f ms" % slowest)
	assert_lt(slowest, WorldView.BUILD_BUDGET_MS)


func test_the_small_things_are_always_in_the_same_place_and_never_on_an_edge() -> void:
	var fields := _chunk_fields(0, 0)
	var first := art.plan_chunk(fields)
	var again := art.plan_chunk(fields)
	var things := 0
	for band in ChunkPlan.DETAIL_BANDS:
		assert_eq(first.details[band]._points, again.details[band]._points)
		things += first.details[band]._points.size()
	assert_gt(things, 0)
	assert_eq(first._whole_tile(1, 1), fields["corners"][0])
	assert_eq(first._whole_tile(8, 1), -1, "two terrains meet there")


func test_every_kind_of_small_thing_can_be_drawn() -> void:
	var rng := RandomNumberGenerator.new()
	for id: int in TerrainData.ids():
		var look := CartoonGround.look(id)
		for what: String in look["details"]:
			var details := GroundDetails.new()
			details.add(what, Vector2.ZERO, look, rng)
			assert_false(details.is_empty(), what)


# --- Nature and nodes ---------------------------------------------------------

func _object(kind: int, at := Vector2(3, 4)) -> WorldObjectView:
	var object := WorldObjectView.new()
	object.setup({"kind": kind, "x": at.x, "y": at.y})
	objects.add_child(object)
	return object


func test_all_nature_is_drawn_by_code() -> void:
	for kind: int in NATURE:
		var object := _object(kind)
		assert_not_null(object.puppet, "kind %d" % kind)
		assert_null(object._sprite)
		assert_eq(WorldObjectView.texture_paths(kind), [], "no picture to load")
		assert_gt(object.puppet._pen.part_count() + object.puppet._mesh.get_surface_count(), 0)
		assert_false(object.puppet.is_processing(), "it costs nothing while it stands")
		assert_eq(object.scale, WorldTilt.UPRIGHT)


func test_a_kind_that_does_not_exist_gets_the_provisional_shape() -> void:
	var object := _object(60000)
	assert_null(object.puppet)
	assert_null(object._sprite)
	object.cast_shadow_in(shadows)
	assert_eq(shadows.get_child_count(), 0)


## Whatever the server puts in the world can be shown, lit and seen through.
func test_every_object_of_the_world_works_as_an_object() -> void:
	WorldObjectView.object_data(1)
	for kind: int in WorldObjectView._objects:
		var data := WorldObjectView.object_data(kind)
		var object := _object(kind)
		assert_not_null(object.puppet, "%s is drawn by code" % data["code"])
		if object.puppet == null:
			continue
		assert_eq(WorldObjectView.texture_paths(kind), [], data["code"])
		object.cast_shadow_in(shadows)
		assert_true(object.covered().has_area(), data["code"])
		if not object.light().is_empty():
			assert_true(object.covered().grow(8).has_point(object.light_point()), "%s shines from itself" % data["code"])
		var moves := object.puppet.is_processing()
		object.set_opacity(0.4)
		object.set_opacity(1.0)
		assert_eq(object.puppet.get_parent(), object, data["code"])
		assert_eq(object.puppet.is_processing(), moves, "%s goes on as before" % data["code"])


func test_all_the_nodes_are_drawn_by_code() -> void:
	var names := {}  # name -> node type
	for word: String in NodeSprite.ART_BY_WORD:
		names["Veta de %s" % word] = NO_NODE_TYPE
	for type: int in NodeSprite.ART_BY_TYPE:
		names["Tipo %d" % type] = type
	for name: String in names:
		var node := NodeSprite.new()
		add_child_autofree(node)
		node.setup(names[name], name)
		assert_not_null(node.puppet, name)
		assert_false(node._provisional, name)
	var unknown := NodeSprite.new()
	add_child_autofree(unknown)
	unknown.setup(NO_NODE_TYPE, "Algo raro")
	assert_true(unknown._provisional)
	assert_null(unknown.puppet)


func test_a_tree_looks_the_same_every_time_and_not_like_the_others() -> void:
	var one := _object(1, Vector2(3, 4)).puppet
	var same := _object(1, Vector2(3, 4)).puppet
	assert_eq([one.material, one.scale, one.modulate], [same.material, same.scale, same.modulate])
	var sizes := {}
	var drawings := {}
	for i in 40:
		var tree := _object(1, Vector2(i, 4)).puppet
		sizes[tree.scale] = true
		drawings[tree.material] = true
	assert_gt(sizes.size(), 30)
	assert_eq(drawings.size(), SceneryPuppet.VARIANTS, "but they share their drawings")


func test_the_shadow_of_an_object_goes_with_it() -> void:
	var view := _chunk(_chunk_fields(0, 0, [{"kind": 1, "x": 3.0, "y": 4.0}, {"kind": 6, "x": 5.0, "y": 4.0}]), shadows)
	_build(view)
	assert_eq(shadows.get_child_count(), 2)
	var shadow: PuppetShadow = shadows.get_child(0)
	assert_eq(shadow.position, view.objects[0].position)
	assert_false(shadow.is_processing())
	view.free_with_objects()
	for i in 3:
		await get_tree().process_frame
	assert_eq(shadows.get_child_count(), 0)
	assert_eq(objects.get_child_count(), 0)


func test_only_what_casts_a_shadow_in_the_world_has_parallax() -> void:
	var portrait := SceneryPuppet.new()
	add_child_autofree(portrait)
	portrait.setup("node.ore_copper")
	var in_world := SceneryPuppet.new()
	add_child_autofree(in_world)
	in_world.setup("node.ore_copper")
	in_world.cast_shadow_in(shadows)
	assert_ne(portrait.material, in_world.material)
	assert_true((in_world.material as ShaderMaterial).get_shader_parameter("in_world"))
	assert_null((portrait.material as ShaderMaterial).get_shader_parameter("in_world"))
