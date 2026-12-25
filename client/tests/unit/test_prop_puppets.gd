extends GutTest
## Every prop of a village and of the Breaches (world_objects.json, 300 to 361)
## has its drawing, and it takes up what it says (odd/tasks/estilo-cartoon.md).

const FIRST := 300
const LAST := 361
const TILE := 32.0
const STEPS := 12  # points looked at along a curve
const SOFT := 5.0  # pixels that a drawing may miss its body_size by: it moves


func _objects() -> Array:
	return range(FIRST, LAST + 1).map(func(id: int) -> Dictionary: return WorldObjectView.object_data(id))


func _prop(art: String) -> PropPuppet:
	var prop := PropPuppet.new()
	add_child_autofree(prop)
	prop.setup(art)
	return prop


## What the pieces of a drawing cover, without lights nor contact shadow. Props
## are always seen from the front: x and y of the pieces are those of the screen.
static func drawn_area(pen: PuppetPen) -> Rect2:
	var area := Rect2()
	var parts := pen.parts
	for i in range(0, parts.size(), PuppetPen.NUMBERS):
		var a := parts[i]
		var b := parts[i + 1]
		var c := parts[i + 2]
		var grow := parts[i + 3].y
		var piece := Rect2()
		match int(parts[i + 3].x):
			PuppetPen.Kind.LIMB:
				for n in STEPS + 1:
					var t := n / float(STEPS)
					var at := Vector2(a.x, -a.y).lerp(Vector2(b.x, -b.y), t).lerp(Vector2(b.x, -b.y).lerp(Vector2(c.x, -c.y), t), t)
					var dot := Rect2(at, Vector2.ZERO).grow(lerpf(a.w, b.w, t) + grow)
					piece = dot if n == 0 else piece.merge(dot)
			PuppetPen.Kind.BALL:
				piece = Rect2(a.x, -a.y, 0, 0).grow_individual(b.x + grow, b.y + grow, b.x + grow, b.y + grow)
			PuppetPen.Kind.ELLIPSE:
				var wide := Vector2(b.x * cos(b.z), b.y * sin(b.z)).length() + grow
				var tall := Vector2(b.x * sin(b.z), b.y * cos(b.z)).length() + grow
				piece = Rect2(a.x, a.y, 0, 0).grow_individual(wide, tall, wide, tall)
			PuppetPen.Kind.SLAB:
				piece = Rect2(a.x, -a.y, 0, 0).expand(Vector2(b.x, -b.y)).expand(Vector2(c.x, -c.y))
				piece = piece.expand(Vector2(a.x + c.x - b.x, -a.y - c.y + b.y)).grow(grow)
			_:
				continue
		area = area.merge(piece) if area.has_area() else piece
	return area


func test_every_prop_has_a_card_and_a_drawing() -> void:
	for object: Dictionary in _objects():
		var art: String = object["art"]
		assert_true(PropPuppet.has_card(art), art)
		var pen := _prop(art).pose()
		assert_between(pen.part_count(), 2, PuppetPen.MAX_PARTS, "pieces of " + art)
	assert_false(PropPuppet.has_card("tree_oak"), "nature is of SceneryPuppet")


func test_every_shape_of_the_cards_exists() -> void:
	var shapes := PropShapes.new()
	for art: String in PropPuppet.prop_cards():
		for part: Array in PropPuppet.prop_cards()[art]["parts"]:
			assert_true(shapes.has_method(part[0]), "%s in %s" % [part[0], art])


func test_it_is_as_wide_as_its_footprint() -> void:
	for object: Dictionary in _objects():
		if object.has("footprint"):
			var wide: float = object["footprint"][0] * TILE
			assert_almost_eq(drawn_area(_prop(object["art"]).pose()).size.x, wide, wide * 0.25, object["art"])


func test_body_size_is_what_is_drawn() -> void:
	for object: Dictionary in _objects():
		var prop := _prop(object["art"])
		var area := drawn_area(prop.pose())
		assert_almost_eq(prop.body_size.x, maxf(area.end.x, -area.position.x) * 2.0, SOFT * 2.0, "width of " + object["art"])
		assert_almost_eq(prop.body_size.y, -area.position.y, SOFT, "height of " + object["art"])


func test_what_gives_light_says_from_where() -> void:
	for object: Dictionary in _objects():
		if object.has("light"):
			var prop := _prop(object["art"])
			assert_true(PropPuppet.prop_cards()[object["art"]].has("light_height"), object["art"])
			assert_between(prop.light_height(), 1.0, prop.body_size.y, object["art"])


func test_only_what_moves_spends_time() -> void:
	for object: Dictionary in _objects():
		var prop := _prop(object["art"])
		assert_eq(prop.is_processing(), prop.moves(), object["art"])


func test_what_moves_keeps_its_number_of_pieces() -> void:
	# The equal ones share a mesh, so it cannot need a bigger one later.
	for object: Dictionary in _objects():
		var prop := _prop(object["art"])
		if prop.moves():
			var before := prop.pose().parts.duplicate()
			await wait_seconds(0.12)
			var after := prop.pose().parts
			assert_eq(after.size(), before.size(), object["art"])
			assert_ne(after, before, object["art"] + " moves")


func test_equal_props_share_their_drawing() -> void:
	var one := _prop("prop.barrel@closed")
	var other := _prop("prop.barrel@closed")
	assert_same(one.material, other.material)


func test_a_fence_fills_its_tile() -> void:
	var area := drawn_area(_prop("prop.fence_wood@straight_h").pose())
	assert_lt(area.position.x, -TILE / 2.0)
	assert_gt(area.end.x, TILE / 2.0)
	var down := drawn_area(_prop("prop.fence_wood@straight_v").pose())
	var post := drawn_area(_prop("prop.fence_wood@post").pose())
	assert_almost_eq(down.size.y - post.size.y, TILE * WorldTilt.GROUND, 0.5, "from post to post, a tile seen at a slant")
