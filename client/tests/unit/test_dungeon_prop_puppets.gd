extends GutTest
## The furniture of the dungeons, drawn by code (odd/tasks/estilo-cartoon.md).

const FIRST := 500
const LAST := 590
const COUNT := 37
## How much the real width may differ from the footprint, and what is measured
## of it: a sail or an arm may stick out higher up.
const WIDTH_MARGIN := 0.25
const BASE_HEIGHT := 40.0
const SIZE_MARGIN := 5.0

var _all: Array[Dictionary] = []


func before_all() -> void:
	var read: Dictionary = JSON.parse_string(FileAccess.get_file_as_string("res://data/world_objects.json"))
	for object: Dictionary in read["objects"]:
		if int(object["id"]) >= FIRST and int(object["id"]) <= LAST:
			_all.append(object)


func _prop(art: String, place := Vector2.ZERO) -> DungeonPropPuppet:
	var puppet := DungeonPropPuppet.new()
	puppet.setup(art, place)
	add_child_autofree(puppet)
	return puppet


## Leaves in the pen of the puppet the pieces of that moment.
func _pieces(puppet: DungeonPropPuppet, moment: int) -> PackedVector4Array:
	puppet._phase = float(moment) / puppet.loop_length()
	puppet._random.seed = hash(puppet._art)
	return puppet.pose().parts


## What the pieces cover, from [param lowest] (y down) to the ground, without
## the glows, which fade to nothing.
func _drawn(parts: PackedVector4Array, lowest := -INF) -> Rect2:
	var least := Vector2(INF, INF)
	var most := Vector2(-INF, -INF)
	for i in range(0, parts.size(), PuppetPen.NUMBERS):
		var a := parts[i]
		var b := parts[i + 1]
		var c := parts[i + 2]
		var points: Array[Vector2] = []
		var radii := Vector2.ZERO
		match int(parts[i + 3].x):
			PuppetPen.Kind.FLAT_LIMB:
				for n in 9:
					var t := n / 8.0
					var from := Vector2(a.x, a.y).lerp(Vector2(b.x, b.y), t)
					var to := Vector2(b.x, b.y).lerp(Vector2(c.x, c.y), t)
					points.append(from.lerp(to, t))
				radii = Vector2.ONE * minf(a.w, b.w)
			PuppetPen.Kind.BALL:
				points.append(Vector2(a.x, -a.y))
				radii = Vector2(b.x, b.y)
			PuppetPen.Kind.ELLIPSE:
				points.append(Vector2(a.x, a.y))
				radii = Vector2(b.x, b.y)
			PuppetPen.Kind.SLAB:
				for corner: Vector2 in [Vector2(a.x, a.y), Vector2(b.x, b.y), Vector2(c.x, c.y), Vector2(a.x + c.x - b.x, a.y + c.y - b.y)]:
					points.append(Vector2(corner.x, -corner.y))
			PuppetPen.Kind.LIMB:
				for point: Vector2 in [Vector2(a.x, a.y), Vector2(c.x, c.y)]:
					points.append(Vector2(point.x, -point.y))
				radii = Vector2.ONE * minf(a.w, b.w)
		radii += Vector2.ONE * parts[i + 3].y
		for point in points:
			if point.y >= lowest:
				least = least.min(point - radii)
				most = most.max(point + radii)
	return Rect2(least, most - least)


func test_every_dungeon_object_has_its_card_and_its_drawing() -> void:
	assert_eq(_all.size(), COUNT)
	for object in _all:
		var art: String = object["art"]
		assert_true(DungeonPropPuppet.has_card(art), art)
		var puppet := _prop(art)
		for moment in puppet.loop_length():
			var count := _pieces(puppet, moment).size() / PuppetPen.NUMBERS
			assert_between(count, 4, PuppetPen.MAX_PARTS, "%s, moment %d" % [art, moment])


func test_there_are_no_cards_without_an_object() -> void:
	var arts := _all.map(func(object: Dictionary) -> String: return object["art"])
	for art: String in DungeonPropPuppet.cards():
		assert_has(arts, art)
	assert_false(DungeonPropPuppet.has_card("tree_oak"), "nature has its own cards")


func test_it_fills_the_width_of_its_footprint() -> void:
	for object in _all:
		if not object.has("footprint"):
			continue
		var puppet := _prop(object["art"])
		var wide := _drawn(_pieces(puppet, 0), -BASE_HEIGHT).size.x
		var tiles: float = object["footprint"][0] * 32.0
		assert_between(wide, tiles * (1.0 - WIDTH_MARGIN), tiles * (1.0 + WIDTH_MARGIN), object["art"])


func test_the_size_of_the_card_is_the_one_of_the_drawing() -> void:
	for object in _all:
		var puppet := _prop(object["art"])
		var all := _drawn(_pieces(puppet, 0))
		for moment in range(1, puppet.loop_length()):
			all = all.merge(_drawn(_pieces(puppet, moment)))
		var wide := maxf(-all.position.x, all.end.x) * 2.0
		assert_almost_eq(puppet.body_size.x, wide, SIZE_MARGIN, "%s, width" % object["art"])
		assert_almost_eq(puppet.body_size.y, -all.position.y, SIZE_MARGIN, "%s, height" % object["art"])
		assert_lt(all.end.y, 12.0, "%s stands on the ground" % object["art"])


func test_what_gives_light_says_from_where() -> void:
	for object in _all:
		if object.has("light"):
			var puppet := _prop(object["art"])
			assert_has(DungeonPropPuppet.cards()[object["art"]], "light_at", object["art"])
			assert_between(puppet.light_height(), 5.0, puppet.body_size.y, object["art"])


func test_what_was_animated_still_moves_and_the_rest_costs_nothing() -> void:
	for object in _all:
		var puppet := _prop(object["art"])
		if object.has("frames"):
			assert_gt(puppet.loop_length(), 1, object["art"])
		assert_eq(puppet.is_processing(), puppet.loop_length() > 1, object["art"])


func test_equal_props_share_their_drawings() -> void:
	var one := _prop("prop.marble_column", Vector2(10, 10))
	var other := _prop("prop.marble_column", Vector2(900, 40))
	assert_same(one.material, other.material)
	assert_eq(other.scale, Vector2.ONE, "what has a footprint has no random size")


func test_drawing_a_moment_does_not_change_the_others() -> void:
	DungeonPropPuppet._moments.clear()
	var pendulum := _prop("prop.pendulum")
	pendulum.show_moment(6)
	var there: PackedVector4Array = pendulum.material.get_shader_parameter("parts").duplicate()
	var seen := pendulum.material
	pendulum.show_moment(18)
	assert_eq(seen.get_shader_parameter("parts"), there)
	assert_ne(pendulum.material.get_shader_parameter("parts"), there)


func test_the_shadow_follows_the_moment() -> void:
	var layer := Node2D.new()
	add_child_autofree(layer)
	var pendulum := _prop("prop.pendulum")
	pendulum.show_moment(0)
	pendulum.cast_shadow_in(layer)
	var still := pendulum.material
	var cast := pendulum.shadow.material
	pendulum.show_moment(6)
	assert_ne(pendulum.material, still)
	assert_ne(pendulum.shadow.material, cast)
	assert_true(pendulum.material.get_shader_parameter("in_world"))
