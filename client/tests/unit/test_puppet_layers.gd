extends GutTest
## What goes in front of what in a person, walking in the eight directions.
## The pieces of a pen are painted in order: the last one is on top.

const EIGHT := 8
const STAFF_CLASS := 5
const GEM := Color("ffe27a")


func _person(look: Dictionary, yaw: float, walked := -1.0) -> CharacterPuppet:
	var puppet := CharacterPuppet.new()
	add_child_autofree(puppet)
	puppet.setup(int(look.get("race", 1)), look)
	puppet._yaw = yaw
	puppet._speed = 128.0 if walked >= 0.0 else 0.0
	puppet.moving = walked >= 0.0
	puppet.walked = maxf(walked, 0.0)
	puppet._seed = 1.0
	puppet.pose()
	return puppet


## Where the filled pieces of a colour are in the list (solid ones, not outlines).
func _places(puppet: CharacterPuppet, color: Color, kind := -1) -> Array[int]:
	var found: Array[int] = []
	var parts := puppet._pen.parts
	for i in range(0, parts.size(), PuppetPen.NUMBERS):
		var is_line := parts[i + 3].y > 0.0
		if not is_line and absf(parts[i + 3].z) > 0.99 and parts[i + 2].w == PuppetPen._packed(color) and (kind == -1 or int(parts[i + 3].x) == kind):
			found.append(i)
	return found


func _torso(puppet: CharacterPuppet) -> int:
	return _places(puppet, puppet._wear["torso"], PuppetPen.Kind.BALL)[0]


func test_the_near_arm_does_not_hide_its_weapon() -> void:
	for class_id: int in [1, 2, 5, 6, 7, 8, 9]:
		for yaw: float in [-PI / 4, -PI / 2, -PI * 0.75]:
			for step in 8:
				var puppet := _person({"class_id": class_id}, yaw, step / 8.0 * CharacterPuppet.STRIDE)
				var weapon: String = puppet._wear["weapon"]
				var color := CharacterPuppet.STEEL if weapon == "sword" else CharacterPuppet.WOOD
				var sleeve: int = _places(puppet, puppet._wear["torso"], PuppetPen.Kind.LIMB)[-1]
				var hand: int = _places(puppet, puppet._skin, PuppetPen.Kind.BALL)[-1]
				var last: int = _places(puppet, color, PuppetPen.Kind.LIMB)[-1]
				assert_gt(last, sleeve, "%s at %.1f, step %d: over the sleeve" % [weapon, yaw, step])
				assert_gt(hand, last, "%s at %.1f, step %d: in the fist" % [weapon, yaw, step])


func test_the_light_of_a_staff_behind_the_head_does_not_show_over_it() -> void:
	var puppet := _person({"class_id": STAFF_CLASS}, PI / 2)
	var head: int = _places(puppet, puppet._skin, PuppetPen.Kind.BALL)[-1]
	for i in range(0, puppet._pen.parts.size(), PuppetPen.NUMBERS):
		if int(puppet._pen.parts[i + 3].x) == PuppetPen.Kind.GLOW and puppet._pen.parts[i + 2].w == PuppetPen._packed(GEM):
			assert_lt(i, head)


func test_long_hair_and_beards_hang_on_their_own_side_of_the_body() -> void:
	for race in range(1, 9):
		for style: int in [2, 5]:
			var puppet := _person({"race": race, "hair_style": style}, 0.0)
			for i in _places(puppet, puppet._hair, PuppetPen.Kind.LIMB):
				assert_lt(i, _torso(puppet), "race %d, hair %d, from the front" % [race, style])
		for beard: int in [1, 2, 3]:
			var puppet := _person({"race": race, "beard": beard}, PI)
			assert_false(_places(puppet, puppet._hair, PuppetPen.Kind.LIMB).is_empty())
			for i in _places(puppet, puppet._hair, PuppetPen.Kind.LIMB):
				assert_lt(i, _torso(puppet), "race %d, beard %d, from behind" % [race, beard])


func test_the_mouth_shows_over_the_beard() -> void:
	for beard in 4:
		var puppet := _person({"beard": beard}, 0.0)
		var smile := -1
		var mouth := puppet.mouth_at()
		for i in _places(puppet, PuppetPen.INK, PuppetPen.Kind.FLAT_LIMB):
			var at := puppet._pen.parts[i]
			if Vector2(at.x, at.y).distance_to(mouth) < 4.0:
				smile = i
		assert_gt(smile, -1, "beard %d" % beard)
		for i in _places(puppet, puppet._hair, PuppetPen.Kind.LIMB):
			assert_lt(i, smile, "beard %d" % beard)


func test_the_knot_of_a_headband_is_behind_the_head() -> void:
	for class_id: int in [4, 10]:
		var puppet := _person({"class_id": class_id}, 0.0)
		var head: int = _places(puppet, puppet._skin, PuppetPen.Kind.BALL)[0]
		for i in _places(puppet, puppet._skin, PuppetPen.Kind.BALL):
			if puppet._pen.parts[i + 1].x > puppet._pen.parts[head + 1].x:
				head = i
		for i in _places(puppet, puppet._wear["hat_color"], PuppetPen.Kind.LIMB):
			assert_lt(i, head, "class %d" % class_id)


func test_the_shield_stays_on_its_side_while_walking() -> void:
	for direction in EIGHT:
		var sides := {}
		for step in 11:
			var puppet := _person({"class_id": 1}, direction * PI / 4, step / 11.0 * CharacterPuppet.STRIDE)
			var parts := puppet._pen.parts
			for i in _places(puppet, puppet._wear["trim"], PuppetPen.Kind.BALL):
				if is_equal_approx(parts[i + 1].x, 8.2):
					sides[i > _torso(puppet)] = true
		assert_eq(sides.size(), 1, "direction %d" % direction)


## The hand is as solid as the arm it ends: no see-through hands.
func test_an_arm_over_the_body_has_a_whole_hand() -> void:
	for class_id: int in [0, 5, 10]:
		for direction in EIGHT:
			for step in 11:
				var puppet := _person({"class_id": class_id}, direction * PI / 4, step / 11.0 * CharacterPuppet.STRIDE)
				var parts := puppet._pen.parts
				var hands := 0
				var arms := 0
				for i in range(_torso(puppet), parts.size(), PuppetPen.NUMBERS):
					if parts[i + 3].y > 0.0:
						continue
					if parts[i + 2].w == PuppetPen._packed(puppet._wear["torso"]) and int(parts[i + 3].x) == PuppetPen.Kind.LIMB:
						arms += 1
					elif is_equal_approx(parts[i + 1].x, CharacterPuppet.HAND) and int(parts[i + 3].x) == PuppetPen.Kind.BALL and absf(parts[i + 3].z) > 0.99:
						hands += 1
				assert_true(hands >= arms, "class %d, direction %d, step %d" % [class_id, direction, step])


func test_the_near_ear_is_over_the_head() -> void:
	for race: int in [3, 4, 5, 6, 7]:
		for yaw: float in [PI / 2, -PI / 2]:
			var puppet := _person({"race": race, "hair_style": 2}, yaw)
			var hair: int = _places(puppet, puppet._hair)[-1]
			var ears := _places(puppet, puppet._skin, PuppetPen.Kind.LIMB)
			if race == 4:  # round, with a darker edge instead of a line
				ears = _places(puppet, puppet._skin.darkened(0.16), PuppetPen.Kind.BALL)
			assert_false(ears.is_empty())
			assert_gt(ears[-1], hair, "race %d" % race)


func test_the_mouth_does_not_leave_the_beard_on_turning() -> void:
	for race in range(1, 9):
		for yaw: float in [0.0, PI / 4, -PI / 4]:
			var puppet := _person({"race": race, "beard": 2}, yaw)
			var parts := puppet._pen.parts
			var beard: int = _places(puppet, puppet._hair, PuppetPen.Kind.LIMB).filter(func(i: int) -> bool: return parts[i].w > 5.0)[-1]
			var chin := puppet._pen.project(Vector3(parts[beard].x, parts[beard].y, parts[beard].z))
			assert_lt(absf(puppet.mouth_at().x - chin.x), 2.5, "race %d at %.1f" % [race, yaw])


func test_the_face_stays_inside_the_hood() -> void:
	for step in 24:
		var puppet := _person({"race": 8, "class_id": 8}, step * TAU / 24)
		var parts := puppet._pen.parts
		var shell: int = _places(puppet, puppet._wear["hat_color"], PuppetPen.Kind.BALL)[-1]
		var middle := puppet._pen.project(Vector3(parts[shell].x, parts[shell].y, parts[shell].z))
		for i in _places(puppet, puppet._skin, PuppetPen.Kind.ELLIPSE):
			assert_lt(absf(parts[i].x - middle.x) + parts[i + 1].x, parts[shell + 1].x, "turned %d of 24" % step)


func test_not_everybody_smiles() -> void:
	var face := CharacterFace.new()
	face.setup({})
	assert_almost_eq(float(face.shape["curve"]), 0.0, 0.2, "the first mouth is calm")
	var seen := {}
	for option in 6:
		face.setup({"mouth": option})
		seen[str(face.shape)] = true
		face.setup({"eyes": option})
		seen[str(face.shape)] = true
		face.setup({"brows": option})
		seen[str(face.shape)] = true
	assert_eq(seen.size(), 16, "all the options differ (the first of each is the same face)")


func test_the_face_changes_with_what_happens() -> void:
	var puppet := _person({}, 0.0)
	var calm: Dictionary = puppet._face.shape.duplicate()
	puppet.action.hurt()
	puppet._time += 0.15
	puppet.pose()
	assert_eq(puppet._face.mood, CharacterFace.Mood.PAINED)
	assert_ne(puppet._face.shape, calm)
	puppet.action.stop()
	puppet._time += 1.0
	puppet.pose()
	for key: String in calm:
		assert_almost_eq(float(puppet._face.shape[key]), float(calm[key]), 0.01, key)


func test_nothing_is_half_transparent_when_it_stands() -> void:
	for race in range(1, 9):
		for class_id in range(1, 11):
			for direction in EIGHT:
				var puppet := _person({"race": race, "class_id": class_id}, direction * PI / 4)
				var parts := puppet._pen.parts
				var half := 0
				for i in range(0, parts.size(), PuppetPen.NUMBERS):
					if int(parts[i + 3].x) != PuppetPen.Kind.GLOW and parts[i + 2].w in [PuppetPen._packed(puppet._skin), PuppetPen._packed(CharacterPuppet.STEEL), PuppetPen._packed(CharacterPuppet.WOOD)]:
						half += int(absf(parts[i + 3].z) > 0.02 and absf(parts[i + 3].z) < 0.98)
				assert_eq(half, 0, "race %d, class %d, direction %d" % [race, class_id, direction])


func test_the_hair_does_not_reach_the_brows() -> void:
	for race in range(1, 9):
		for style in 6:
			for brows in 6:
				var puppet := _person({"race": race, "hair_style": style, "brows": brows}, 0.0)
				var parts := puppet._pen.parts
				var top := INF
				for i in _places(puppet, puppet._hair.darkened(0.42), PuppetPen.Kind.FLAT_LIMB):
					top = minf(top, minf(parts[i].y, parts[i + 1].y))
				assert_lt(top, INF, "it has brows")
				var head: int = _places(puppet, puppet._skin, PuppetPen.Kind.BALL)[-1]
				for i in _places(puppet, puppet._hair, PuppetPen.Kind.BALL):
					if i > head:
						var low := puppet._pen.project(Vector3(parts[i].x, parts[i].y, parts[i].z)).y + puppet._pen.flat_radii(Vector3(parts[i + 1].x, parts[i + 1].y, parts[i + 1].z)).y
						assert_lt(low, top + 0.8, "race %d, hair %d, brows %d" % [race, style, brows])


func test_the_shirt_does_not_reach_the_boots() -> void:
	for race in range(1, 9):
		var puppet := _person({"race": race, "class_id": 1}, 0.0)
		var parts := puppet._pen.parts
		var belly := _torso(puppet)
		var low := puppet._pen.project(Vector3(parts[belly].x, parts[belly].y, parts[belly].z)).y + puppet._pen.flat_radii(Vector3(parts[belly + 1].x, parts[belly + 1].y, parts[belly + 1].z)).y
		assert_lt(low, -6.0, "race %d shows its trousers" % race)


func test_the_face_goes_with_the_head_in_a_gesture() -> void:
	var puppet := _person({"class_id": 10}, 0.0)
	puppet.set_process(false)
	assert_true(puppet.do_gesture("hop"))
	for step in 20:
		puppet._time += 0.06
		puppet._gesture.advance(0.06, true, 0.0)
		puppet.pose()
		var parts := puppet._pen.parts
		var brows := _places(puppet, puppet._hair.darkened(0.42), PuppetPen.Kind.FLAT_LIMB)
		var fold := _places(puppet, puppet.eyelid, PuppetPen.Kind.EYE)
		if fold.is_empty():
			continue
		var eye := PuppetPen.new()
		eye.yaw = 0.0
		var at := eye.project(Vector3(parts[fold[0]].x, parts[fold[0]].y, parts[fold[0]].z) + Vector3(parts[fold[0] + 1].x, parts[fold[0] + 1].y, parts[fold[0] + 1].z))
		assert_between(at.y - parts[brows[0]].y, 1.0, 10.0, "step %d: the brow is just over its eye" % step)


## From one side as from the front: at the height of the ear, only skin before it.
func test_there_is_no_hair_before_the_ears() -> void:
	for race in range(1, 9):
		for style in 6:
			for yaw: float in [PI / 2, -PI / 2]:
				var puppet := _person({"race": race, "hair_style": style}, yaw)
				var pen := puppet._pen
				var parts := pen.parts
				var skin := _places(puppet, puppet._skin, PuppetPen.Kind.BALL).filter(func(i: int) -> bool: return parts[i + 1].x > 9.0)
				var head: int = skin[-1]
				var center := Vector3(parts[head].x, parts[head].y, parts[head].z)
				var big := parts[head + 1].y / CharacterPuppet.HEAD_SIZE.y
				var cheek := pen.project(center + Vector3(0, 0.0, 2.6 * big))
				for i in _places(puppet, puppet._hair, PuppetPen.Kind.BALL):
					if i < head:
						continue
					var at := pen.project(Vector3(parts[i].x, parts[i].y, parts[i].z))
					var radii := pen.flat_radii(Vector3(parts[i + 1].x, parts[i + 1].y, parts[i + 1].z))
					assert_gt(((cheek - at) / radii).length(), 1.0, "race %d, hair %d, at %.1f" % [race, style, yaw])
