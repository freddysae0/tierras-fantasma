extends GutTest
## The buildings of the races, drawn by code (odd/tasks/estilo-cartoon.md, S1).

const FIRST_ID := 100
const LAST_ID := 177


## The buildings of world_objects.json: art -> its width in pixels.
func _widths() -> Dictionary:
	var widths := {}
	for object: Dictionary in JSON.parse_string(FileAccess.get_file_as_string("res://data/world_objects.json"))["objects"]:
		if object["id"] >= FIRST_ID and object["id"] <= LAST_ID:
			widths[object["art"]] = object["footprint"][0] * 32.0
	return widths


func _building(art: String) -> BuildingPuppet:
	var puppet := BuildingPuppet.new()
	add_child_autofree(puppet)
	puppet.setup(art)
	return puppet


## How far to a side and how high the pieces get, without their thickness.
func _farthest(pen: PuppetPen) -> Vector2:
	var most := Vector2.ZERO
	for i in range(0, pen.parts.size(), PuppetPen.NUMBERS):
		var points: Array[Vector2] = []
		match int(pen.parts[i + 3].x):
			PuppetPen.Kind.LIMB, PuppetPen.Kind.SLAB:
				points = [Vector2(pen.parts[i].x, pen.parts[i].y), Vector2(pen.parts[i + 2].x, pen.parts[i + 2].y)]
			PuppetPen.Kind.ELLIPSE:
				points = [Vector2(pen.parts[i].x, -pen.parts[i].y)]
		for point in points:
			most = most.max(Vector2(absf(point.x), point.y))
	return most


func test_every_building_of_the_world_has_its_drawing() -> void:
	var widths := _widths()
	assert_eq(widths.size(), 64)
	assert_eq(BuildingPuppet.arts().size(), 64)
	for art: String in widths:
		assert_true(BuildingPuppet.has_card(art), art)
		var puppet := _building(art)
		for pen: PuppetPen in [puppet.pose(), puppet._lights]:
			assert_between(pen.part_count(), 4, PuppetPen.MAX_PARTS, art)


func test_what_is_not_of_a_race_is_not_ours() -> void:
	for art in ["building.ruin@house", "building.tower_round", "building.human", "building.human@castle", "human@inn", "tree_oak"]:
		assert_false(BuildingPuppet.has_card(art), art)


func test_it_is_as_wide_as_what_it_occupies() -> void:
	var widths := _widths()
	for art: String in widths:
		var puppet := _building(art)
		assert_between(puppet.body_size.x / widths[art], 0.75, 1.25, art)
		assert_eq(puppet.scale, Vector2.ONE, art)


func test_its_size_is_that_of_its_drawing() -> void:
	for art in BuildingPuppet.arts():
		var puppet := _building(art)
		var most := _farthest(puppet.pose())
		assert_between(puppet.body_size.x / 2.0 - most.x, 0.0, 14.0, art)
		assert_between(puppet.body_size.y - most.y, 0.0, 14.0, art)
		assert_between(puppet.light_height(), 1.0, puppet.body_size.y, art)


func test_equal_ones_share_their_drawing_and_races_do_not() -> void:
	var one := _building("building.elf@inn")
	assert_same(one.material, _building("building.elf@inn").material)
	var seen := {}
	for art in BuildingPuppet.arts():
		seen[hash(_building(art).pose().parts)] = art
	assert_eq(seen.size(), 64)


## Nothing moves in them, so they cost nothing in each frame.
func test_it_casts_its_shadow_and_stays_still() -> void:
	var puppet := _building("building.orc@tower")
	var layer: Node2D = autofree(Node2D.new())
	add_child(layer)
	puppet.cast_shadow_in(layer)
	assert_eq(layer.get_child_count(), 1)
	assert_not_null(puppet.shadow)
	assert_false(puppet.is_processing())
