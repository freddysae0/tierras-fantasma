extends GutTest
## What people do while they stand still (odd/tasks/personajes-vivos.md, S4 and S5).

const FRAME := 1.0 / 60.0
const SPEAR := {"outfit": "guard"}


func _person(look: Dictionary = {"class_id": 10}, race: int = 1) -> CharacterPuppet:
	var puppet := CharacterPuppet.new()
	add_child_autofree(puppet)
	puppet.set_process(false)
	puppet.setup(race, look)
	return puppet


## Everybody with a different thing in their hands or on their heads.
func _everybody() -> Array[CharacterPuppet]:
	var all: Array[CharacterPuppet] = []
	for class_id in range(1, 11):
		all.append(_person({"class_id": class_id, "hair_style": class_id % 6, "beard": class_id % 4}, 1 + class_id % 8))
	all.append(_person(SPEAR))
	return all


func _live(puppet: CharacterPuppet, seconds: float) -> void:
	for i in roundi(seconds / FRAME):
		puppet._process(FRAME)


## Where its hands and the middle of its head are on screen, in this order: the
## biggest ball of skin is the head, and those of the size of a hand, the hands.
func _marks(puppet: CharacterPuppet) -> Array[Vector2]:
	var pen := puppet.pose()
	var skin := PuppetPen._packed(puppet._skin)
	var hands: Array[Vector2] = []
	var head := Vector2.ZERO
	var most := 0.0
	pen.place(Transform3D.IDENTITY)
	for n in range(0, pen.parts.size(), PuppetPen.NUMBERS):
		if int(pen.parts[n + 3].x) != PuppetPen.Kind.BALL or pen.parts[n + 2].w != skin:
			continue
		var at := pen.project(Vector3(pen.parts[n].x, pen.parts[n].y, pen.parts[n].z))
		if is_equal_approx(pen.parts[n + 1].y, CharacterPuppet.HAND):
			if not hands.any(func(other: Vector2) -> bool: return other.is_equal_approx(at)):
				hands.append(at)
		elif pen.parts[n + 1].y > most:
			most = pen.parts[n + 1].y
			head = at
	hands.sort_custom(func(a: Vector2, b: Vector2) -> bool: return a.x < b.x)
	hands.append(head)
	return hands


## The farthest that any mark has gone. Hands can cross each other, so each one
## is compared with the nearest.
func _farthest(before: Array[Vector2], after: Array[Vector2]) -> float:
	var most := before[-1].distance_to(after[-1])
	for i in after.size() - 1:
		var nearest := INF
		for j in before.size() - 1:
			nearest = minf(nearest, before[j].distance_to(after[i]))
		most = maxf(most, nearest)
	return most


func test_there_are_the_ones_asked_for_and_seven_or_eight_more() -> void:
	for what in ["look_around", "stretch", "squat"]:
		assert_true(IdleGesture.SECONDS.has(what), what)
	assert_between(IdleGesture.SECONDS.size(), 3 + 7, 3 + 8)
	for puppet in _everybody():
		assert_gte(puppet.gestures().size(), 10, str(puppet.appearance))


func test_they_come_alone_and_never_twice_in_a_row() -> void:
	var puppet := _person()
	var seen: Array[String] = []
	var breathing := 0.0
	var last := ""
	for i in roundi(400.0 / FRAME):
		puppet._process(FRAME)
		var now := puppet.gesture()
		if now == "":
			breathing += FRAME
		elif now != last:
			assert_true(seen.is_empty() or seen[-1] != now, now)
			seen.append(now)
			if seen.size() > 1:
				assert_gte(breathing, IdleGesture.LEAST_REST - 0.1, "a rest between two")
			breathing = 0.0
		last = now
	assert_gt(seen.size(), 25)
	for what in puppet.gestures():
		assert_true(seen.has(what), "%s never came" % what)


func test_a_group_does_not_move_as_one() -> void:
	var group: Array[CharacterPuppet] = []
	for i in 12:
		group.append(_person())
	var starts := {}
	for frame in roundi(12.0 / FRAME):
		for puppet in group:
			puppet._process(FRAME)
			if puppet.gesture() != "" and not starts.has(puppet):
				starts[puppet] = frame
	assert_eq(starts.size(), 12)
	var moments := {}
	for frame: int in starts.values():
		moments[frame / 6] = true  # tenths of a second
	assert_gt(moments.size(), 6, str(starts.values()))


func test_each_one_moves_the_body_and_brings_it_back() -> void:
	for puppet in _everybody():
		var still := _person(puppet.appearance, puppet.race_id)  # the same one, that only breathes
		still.gestures_on = false
		still._seed = puppet._seed
		for facing in [0, 1, 3]:
			for one: CharacterPuppet in [puppet, still]:
				one.facing = facing
				one.settle()
			for what in puppet.gestures():
				puppet._gesture.cut()
				_live(puppet, 0.2)
				var name_of := "%s, %s, facing %d" % [what, puppet.appearance, facing]
				var rest := _marks(puppet)
				var last := rest
				var most := 0.0
				var turned := 0.0
				var stepped := 0.0
				assert_true(puppet.do_gesture(what), name_of)
				for i in roundi(IdleGesture.SECONDS[what] / FRAME) + 1:
					puppet._process(FRAME)
					var now := _marks(puppet)
					assert_lte(puppet._pen.part_count(), PuppetPen.MAX_PARTS)
					if _farthest(last, now) > 5.5:
						fail_test("%s jumps %.1f at %.2f s" % [name_of, _farthest(last, now), i * FRAME])
					most = maxf(most, _farthest(rest, now))
					last = now
					if puppet._resting != null:
						turned = maxf(turned, absf(puppet._resting.head.y))
						stepped = maxf(stepped, maxf(puppet._resting.feet[0].length(), puppet._resting.feet[1].length()))
				still._time = puppet._time
				assert_eq(puppet.gesture(), "", name_of)
				assert_true(most > 2.5 or turned > 0.5 or stepped > 3.0, "%s can be seen" % name_of)
				assert_lt(_farthest(_marks(still), last), 0.1, "%s leaves nothing behind" % name_of)


func test_anything_else_cuts_it_at_once_and_without_a_jump() -> void:
	var reasons := {
		"walk": func(p: CharacterPuppet) -> void: p.moving = true,
		"attack": func(p: CharacterPuppet) -> void: p.action.attack(),
		"cast": func(p: CharacterPuppet) -> void: p.action.cast(1.0),
		"hurt": func(p: CharacterPuppet) -> void: p.action.hurt(),
		"die": func(p: CharacterPuppet) -> void: p.action.die(),
		"turn": func(p: CharacterPuppet) -> void: p.facing = 2,
	}
	for reason: String in reasons:
		for what: String in IdleGesture.SECONDS:
			var puppet := _person({"class_id": 7 if what == "admire_weapon" else 10})
			puppet.do_gesture(what)
			_live(puppet, IdleGesture.SECONDS[what] * 0.45)
			var before := puppet._gesture.pose()
			reasons[reason].call(puppet)
			puppet._process(FRAME)
			assert_eq(puppet.gesture(), "", "%s cuts %s" % [reason, what])
			var after := puppet._gesture.pose()
			assert_almost_eq(after.drop, before.drop, 2.0, what)
			assert_lt(after.head.distance_to(before.head), 0.3, what)
			for i in 2:
				assert_almost_eq(after.hands[i].share, before.hands[i].share, 0.3, what)
			_live(puppet, IdleGesture.LEAVE_SECONDS + 2.0 * FRAME)
			assert_null(puppet._gesture.pose(), "%s has left nothing of %s" % [reason, what])


func test_after_doing_something_it_rests_before_another() -> void:
	var puppet := _person()
	puppet._gesture._rest = 0.01
	puppet.moving = true
	_live(puppet, 0.1)
	puppet.moving = false
	_live(puppet, IdleGesture.LEAST_REST - 0.1)
	assert_eq(puppet.gesture(), "")


func test_who_turns_in_a_menu_or_is_dead_only_breathes() -> void:
	var turning := _person()
	turning.spin = true
	var dead := _person()
	dead.action.die(true)
	var off := _person()
	off.gestures_on = false
	for puppet: CharacterPuppet in [turning, dead, off]:
		assert_false(puppet.do_gesture("squat"))
		for i in roundi(20.0 / FRAME):
			puppet._process(FRAME)
			assert_eq(puppet.gesture(), "")


func test_only_the_creatures_with_the_body_of_a_person_do_them() -> void:
	var people := 0
	for key: String in CreaturePuppet.cards():
		var puppet := CreaturePuppet.new()
		add_child_autofree(puppet)
		puppet.set_process(false)
		puppet.setup_creature(0, key)
		people += int(puppet.is_person())
		assert_eq(puppet.do_gesture("squat"), puppet.is_person(), key)
	assert_gt(people, 0)


## Nothing that needs an empty hand is done with a full one.
func test_the_hands_are_free_for_what_they_do() -> void:
	for puppet in _everybody():
		var held := puppet._gesture.holds
		assert_eq(puppet.gestures().has("scratch_head"), held.has(""), str(held))
		assert_eq(puppet.gestures().has("admire_weapon"), held[1] != "", str(held))
		for what in puppet.gestures():
			puppet._gesture.cut()
			puppet.do_gesture(what)
			for i in 40:
				puppet._gesture.advance(IdleGesture.SECONDS[what] / 41.0, true, 0.0)
				var pose := puppet._gesture.pose()
				if pose == null:
					continue
				for hand in 2:
					if pose.hands[hand].on_head and pose.hands[hand].share > 0.0:
						assert_eq(held[hand], "", "%s with a %s" % [what, held[hand]])
	assert_false(_person({"class_id": 10}).do_gesture("admire_weapon"))
	assert_false(_person().do_gesture("no_such_gesture"))


## The staff and the spear stand on the ground while the body goes up and down.
func test_a_staff_does_not_sink_into_the_ground() -> void:
	for look: Dictionary in [{"class_id": 7}, SPEAR]:
		var puppet := _person(look)
		var still := _person(look)  # the same one, that only breathes
		still.gestures_on = false
		still._seed = puppet._seed
		for what in ["squat", "stretch", "shift_weight", "roll_shoulders"]:
			puppet._gesture.cut()
			for one: CharacterPuppet in [puppet, still]:
				_live(one, 0.2)
			puppet.do_gesture(what)
			for i in roundi(IdleGesture.SECONDS[what] / FRAME):
				puppet._process(FRAME)
				still._process(FRAME)
				if i % 6 == 0:
					var rest := _marks(still)[1]
					var hands := _marks(puppet).slice(0, -1)
					var up := puppet._resting.hop if puppet._resting != null else 0.0
					var near := INF
					for hand: Vector2 in hands:
						near = minf(near, hand.distance_to(rest - Vector2(0, up)))
					assert_lt(near, 0.1, "%s, %.1f s" % [what, i * FRAME])


## A head that turns shows what one on a turned body would.
func test_a_placed_head_is_seen_as_if_the_whole_body_turned() -> void:
	var turned := PuppetPen.new()
	var whole := PuppetPen.new()
	for facing: float in [0.0, 0.7, PI / 2, PI]:
		for turn: float in [-0.9, 0.4]:
			turned.yaw = facing
			turned.place(Transform3D(Basis(Vector3.UP, turn), Vector3.ZERO))
			whole.yaw = facing + turn
			for at: Vector3 in [Vector3(4, 36, 9), Vector3(-10, 30, -3)]:
				assert_almost_eq(turned.project(at), whole.project(at), Vector2.ONE * 0.001)
				assert_almost_eq(turned.depth_of(at), whole.depth_of(at), 0.001)


# --- S5 ---------------------------------------------------------------------------

## How many poses forty people ask for in some seconds.
func _asked(walking: bool, seconds: float) -> int:
	var crowd: Array[CharacterPuppet] = []
	for i in 40:
		var puppet := _person({"class_id": 1 + i % 10})
		puppet.position = Vector2(100, 100)
		puppet.moving = walking
		crowd.append(puppet)
	var asked := 0
	for frame in roundi(seconds / FRAME):
		for puppet in crowd:
			puppet.walked += 2.0 if walking else 0.0
			puppet._process(FRAME)
			if puppet.waiting:
				asked += 1
				puppet.waiting = false
				puppet.pose()
				puppet.put_pose_on()
		PuppetStage._waiting.clear()
	return asked


func test_a_crowd_that_stands_costs_less_than_one_that_walks() -> void:
	var walking := _asked(true, 15.0)
	var standing := _asked(false, 15.0)
	assert_gt(standing, 0)
	assert_lt(standing, walking * 0.85, "standing %d, walking %d" % [standing, walking])


func test_a_gesture_is_as_smooth_as_walking() -> void:
	var puppet := _person()
	puppet.show_pose()
	assert_gt(puppet._until_draw, 0.05)
	puppet.do_gesture("stretch")
	puppet._process(FRAME)
	assert_lte(puppet._until_draw, 1.0 / Puppet.WALK_FPS)
