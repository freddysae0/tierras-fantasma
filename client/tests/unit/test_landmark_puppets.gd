extends GutTest
## The landmarks of the cartoon style (odd/tasks/estilo-cartoon.md, S1): each
## one has its drawing, it fills what it occupies and says its real size.

const FIRST_ID := 180
const LAST_ID := 208
const PERSON := Vector2(28, 50)
const INK := 0x2a1c36

var objects := []


func before_all() -> void:
	var read: Dictionary = JSON.parse_string(FileAccess.get_file_as_string("res://data/world_objects.json"))
	objects = read["objects"].filter(func(o: Dictionary) -> bool: return o["id"] >= FIRST_ID and o["id"] <= LAST_ID)


func _landmark(art: String) -> LandmarkPuppet:
	var puppet := LandmarkPuppet.new()
	add_child_autofree(puppet)
	puppet.setup(art)
	return puppet


## What each piece of a drawing covers, with y down as on screen; light and
## contact shadows do not count.
func _covered(puppet: LandmarkPuppet) -> Array[Rect2]:
	var pen := puppet.pose()
	var found: Array[Rect2] = []
	for i in range(0, pen.parts.size(), PuppetPen.NUMBERS):
		var a := pen.parts[i]
		var b := pen.parts[i + 1]
		var c := pen.parts[i + 2]
		var box := Rect2()
		match int(pen.parts[i + 3].x):
			PuppetPen.Kind.GLOW:
				continue
			PuppetPen.Kind.ELLIPSE:
				var most := Vector2(b.x, b.y) if b.z == 0.0 else Vector2.ONE * maxf(b.x, b.y)
				box = Rect2(Vector2(a.x, a.y) - most, most * 2.0)
			PuppetPen.Kind.SLAB:
				var corners := [Vector2(a.x, -a.y), Vector2(b.x, -b.y), Vector2(c.x, -c.y)]
				corners.append(corners[0] + corners[2] - corners[1])
				box = Rect2(corners[0], Vector2.ZERO)
				for corner: Vector2 in corners:
					box = box.expand(corner)
			PuppetPen.Kind.FLAT_LIMB:
				for step in 6:
					var t := step / 5.0
					var from := Vector2(a.x, a.y).lerp(Vector2(b.x, b.y), t)
					var at := from.lerp(Vector2(b.x, b.y).lerp(Vector2(c.x, c.y), t), t)
					var round_end := Rect2(at, Vector2.ZERO).grow(lerpf(a.w, b.w, t))
					box = round_end if step == 0 else box.merge(round_end)
			_:
				fail_test("a kind of piece this test does not know")
		found.append(box)
	return found


func test_every_landmark_has_its_drawing() -> void:
	assert_eq(objects.size(), 19)
	for object: Dictionary in objects:
		assert_true(LandmarkPuppet.has_card(object["art"]), object["art"])
		var pieces := _landmark(object["art"]).pose().part_count()
		gut.p("%s: %d pieces" % [object["art"], pieces])
		assert_between(pieces, 10, PuppetPen.MAX_PARTS, object["art"])


func test_it_is_as_wide_as_what_it_occupies() -> void:
	for object: Dictionary in objects:
		if object.has("footprint"):
			var wide: float = object["footprint"][0] * 32.0
			assert_between(_landmark(object["art"]).body_size.x, wide * 0.75, wide * 1.25, object["art"])


func test_its_size_is_the_one_drawn() -> void:
	for object: Dictionary in objects:
		var puppet := _landmark(object["art"])
		var whole := Rect2()
		for box in _covered(puppet):
			whole = box if not whole.has_area() else whole.merge(box)
		assert_almost_eq(puppet.body_size.x, whole.size.x, 10.0, object["art"] + " wide")
		assert_almost_eq(puppet.body_size.y, -whole.position.y, 8.0, object["art"] + " tall")
		assert_lt(whole.end.y, 16.0, object["art"] + " stays on its ground")


func test_a_person_fits_under_the_arches() -> void:
	for art: String in ["build.gate_stone@open", "building.ruin@arch"]:
		var way := Rect2(-PERSON.x / 2 - 6, -PERSON.y - 6, PERSON.x + 12, PERSON.y + 6)
		for box in _covered(_landmark(art)):
			# The box of a curve is much bigger than the curve: those are looked at in the review.
			if box.size.x < 40.0:
				assert_false(box.intersects(way), "%s: %s" % [art, box])


func test_the_light_is_inside_the_drawing() -> void:
	for object: Dictionary in objects:
		if object.has("light"):
			var puppet := _landmark(object["art"])
			assert_between(puppet.light_height(), 10.0, puppet.body_size.y, object["art"])


func test_only_what_moves_costs_anything() -> void:
	var tower := _landmark("building.tower_round")
	assert_false(tower.is_processing())
	assert_true(_landmark("building.entrance@clock").is_processing())
	assert_eq(_landmark("building.tower_round").material, tower.material, "they share the drawing")


func test_what_says_it_moves_does_move() -> void:
	for object: Dictionary in objects:
		var puppet := _landmark(object["art"])
		var before := puppet.pose().parts.duplicate()
		puppet._time += 0.4
		assert_eq(puppet.pose().parts != before, puppet.moves(), object["art"])


func test_the_shadow_has_the_same_pieces() -> void:
	for art: String in ["building.tower_round", "build.keep@seal"]:
		var layer := Node2D.new()
		add_child_autofree(layer)
		var puppet := _landmark(art)
		puppet.cast_shadow_in(layer)
		assert_eq(puppet.shadow.material.get_shader_parameter("part_count"), puppet.pose().part_count())
		assert_true(puppet.shadow.material.get_shader_parameter("is_shadow"))
