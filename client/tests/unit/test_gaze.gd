extends GutTest
## The eyes of the puppets (odd/tasks/personajes-vivos.md, S3 and S5): they blink,
## dart about and look at what happens near them.

const FRAME := 1.0 / 60.0
const PLAYER := Opcodes.ObjectType.OBJECT_PLAYER
const CREATURE := Opcodes.ObjectType.OBJECT_CREATURE

var _guid := 0


func _gaze(luck := 1) -> Gaze:
	var gaze := Gaze.new()
	gaze.luck.seed = luck
	return gaze


func _person(race := 1) -> CharacterPuppet:
	var puppet := CharacterPuppet.new()
	add_child_autofree(puppet)
	puppet.set_process(false)
	puppet.setup(race, {"class_id": 1})
	return puppet


# --- Blinking ---------------------------------------------------------------------

## The moments when the eyes get shut, in [param seconds].
func _blinks(gaze: Gaze, seconds: float) -> Array[float]:
	var found: Array[float] = []
	var was_shut := false
	for i in int(seconds / FRAME):
		gaze.advance(FRAME, 0.0, false)
		if gaze.is_shut() and not was_shut:
			found.append(i * FRAME)
		was_shut = gaze.is_shut()
	return found


func test_it_blinks_often_and_never_like_a_clock() -> void:
	var blinks := _blinks(_gaze(), 120.0)
	assert_between(blinks.size(), 30, 80, "one every 1.5 to 4 seconds")
	var gaps: Array[float] = []
	for i in range(1, blinks.size()):
		gaps.append(blinks[i] - blinks[i - 1])
	assert_lt(gaps.max(), 5.5)
	assert_gt(gaps.max() - gaps.min(), 2.0, "irregular")
	assert_true(gaps.any(func(gap: float) -> bool: return gap < 0.5), "sometimes, twice in a row")


func test_the_lids_come_down_and_go_up() -> void:
	var gaze := _gaze()
	var last := gaze.open
	var half_way := 0
	for i in 600:
		gaze.advance(FRAME, 0.0, false)
		assert_lt(absf(gaze.open - last), 0.6, "it is not a cut")
		half_way += int(gaze.open > 0.1 and gaze.open < 0.9)
		last = gaze.open
	assert_gt(half_way, 12)


func test_a_group_does_not_blink_together() -> void:
	var first := _person()
	var second := _person()
	assert_ne(first.gaze.luck.seed, second.gaze.luck.seed)


# --- Looking ----------------------------------------------------------------------

func _after(gaze: Gaze, seconds: float, yaw := 0.0, ahead := false) -> Gaze:
	for i in int(seconds / FRAME):
		gaze.advance(FRAME, yaw, ahead)
	return gaze


## How much of the time it looks at something at one side: -1 left, 1 right.
func _share(gaze: Gaze, side: float, yaw: float, ahead := false) -> float:
	var looking := 0
	for i in 3600:
		gaze.watch(Vector2(side * 100.0, 0))
		gaze.advance(FRAME, yaw, ahead)
		looking += int(gaze.turn * side > Gaze.MOST_TURN - 0.05)
	return looking / 3600.0


func _watching(gaze: Gaze, offset: Vector2) -> Gaze:
	gaze.watch(offset, 0.0, 60.0)
	return gaze


func test_it_looks_at_what_calls_its_attention() -> void:
	for side: float in [-1.0, 1.0]:
		assert_gt(_share(_gaze(), side, 0.0), 0.6, "to that side most of the time")
	assert_gt(_after(_watching(_gaze(), Vector2(100, 0)), 0.4).pupil(0.0).x, 0.2, "and soon")


## What is to the right of the screen is right in front of one that looks there.
func test_the_side_depends_on_where_the_body_looks() -> void:
	assert_almost_eq(_after(_watching(_gaze(), Vector2(100, 0)), 0.4, PI / 2).turn, 0.0, 0.05)
	assert_lt(_after(_watching(_gaze(), Vector2(100, 0)), 0.4, PI * 0.8).turn, -0.5)


func test_nobody_has_eyes_in_the_back_of_the_head() -> void:
	var gaze := _gaze()
	var turns := []
	for i in 3600:
		gaze.watch(Vector2(5, -100))
		gaze.advance(FRAME, 0.0, false)
		turns.append(gaze.turn)
		assert_between(gaze.turn, -Gaze.MOST_TURN, Gaze.MOST_TURN)
	assert_lt(turns.min(), -0.1, "it wanders")
	assert_gt(turns.max(), 0.1)


func test_it_forgets_what_nobody_reminds_it_of() -> void:
	var gaze := _gaze()
	gaze.watch(Vector2(100, 0), 0.0, 1.0)
	_after(gaze, 1.1)
	assert_false(gaze.is_watching())


func test_with_nothing_to_see_the_eyes_dart_and_rest() -> void:
	var gaze := _gaze()
	var moves := 0
	var frames := 0
	var was := 0.0
	var turning := false
	for i in 3600:
		gaze.advance(FRAME, 0.0, false)
		var now_turning := absf(gaze.turn - was) > 0.001
		moves += int(now_turning and not turning)
		frames += int(now_turning)
		turning = now_turning
		was = gaze.turn
	assert_gt(moves, 15, "in a minute")
	assert_lt(frames / float(moves), 9.0, "each one takes less than 0.15 s")


func test_walking_it_looks_ahead() -> void:
	var gaze := _gaze()
	var ahead := 0
	for i in 3600:
		gaze.advance(FRAME, 0.0, true)
		ahead += int(absf(gaze.turn) < 0.3)
	assert_gt(ahead / 3600.0, 0.75)
	assert_lt(_share(_gaze(), 1.0, 0.0, true), 0.5, "what is at its side only gets a glance")


# --- The drawing ------------------------------------------------------------------

## The pieces of the eyes: [place in the eye, how big, lid and slant, colour].
func _pieces(pen: PuppetPen) -> Array:
	var found := []
	for i in range(0, pen.parts.size(), PuppetPen.NUMBERS):
		if int(pen.parts[i + 3].x) == PuppetPen.Kind.EYE:
			var c := pen.parts[i + 2]
			found.append([Vector2(c.x, c.y), c.z, pen.parts[i + 3].w, c.w])
	return found


func test_the_pupil_moves_inside_the_white() -> void:
	var puppet := _person()
	puppet.gaze.luck.seed = 1
	var places := {}
	for i in 1200:
		puppet._process(FRAME)
		for piece: Array in _pieces(puppet.pose()):
			if piece[3] == PuppetPen.INK_PACKED and piece[1] < 1.0:
				places[piece[0].snappedf(0.1)] = true
				assert_lt(piece[0].length() + piece[1] * 0.75, 1.0, "most of it is always seen")
	assert_gt(places.size(), 4)


func test_the_eyes_say_where_the_body_looks() -> void:
	var gaze := _gaze()
	assert_almost_eq(gaze.pupil(0.0).x, 0.0, 0.01)
	assert_gt(gaze.pupil(PI / 2).x, 0.3)
	assert_lt(gaze.pupil(-PI / 2).x, -0.3)


## In no direction does an eye come out of the head.
func test_the_eyes_stay_on_the_face() -> void:
	for race in range(1, 9):
		var puppet := _person(race)
		var big: float = CharacterPuppet.data()["races"][str(race)].get("head", 1.0)
		for direction in 16:
			puppet._yaw = direction * TAU / 16
			var pen := puppet.pose()
			var edge := pen.flat_radii(CharacterPuppet.HEAD_SIZE * big).x + PuppetPen.OUTLINE
			for i in range(0, pen.parts.size(), PuppetPen.NUMBERS):
				if int(pen.parts[i + 3].x) != PuppetPen.Kind.EYE:
					continue
				var b := pen.parts[i + 1]
				var from := Vector3(b.x, b.y, b.z)
				var half := (pen.parts[i].w + pen.parts[i + 3].y) * PuppetPen.narrowed(pen.depth_of(from) / from.length())
				assert_lt(absf(pen.project(from).x) + half, edge, "race %d, direction %d" % [race, direction])


func test_the_lid_of_skin_comes_down_over_the_eye() -> void:
	var puppet := _person()
	assert_eq(_pieces(puppet.pose()).size(), 12, "two eyes: fold, lid, outline, white, pupil and shine")
	puppet.gaze.open = 0.0
	assert_true(puppet.blinking())
	assert_eq(_pieces(puppet.pose()).size(), 4, "shut, the eye is still there: its fold and its lid")
	puppet.eyelid = Color.TRANSPARENT
	assert_eq(_pieces(puppet.pose()).size(), 0, "without a lid, only a line")


## Anger, sleep, surprise: whoever draws the face says how the lid is.
func test_the_lid_can_be_told_how_shut_and_how_slanted_it_is() -> void:
	var puppet := _person()
	puppet.eyelid = Color.TRANSPARENT
	puppet.gaze.lift = 1.0  # looking up does not open what was told to be shut
	var lids: Array[Vector2] = []
	for wanted: Array in [[0.0, 0.0], [0.6, 0.0], [0.6, 0.5], [0.6, -0.5], [1.0, 0.0]]:
		var pen := PuppetPen.new()
		pen.group(Vector3.ZERO)
		puppet.eye(pen, Vector3.ZERO, Vector3(0, 0, 10), Vector2(6, 6), Color.WHITE, PuppetPen.INK, wanted[0], wanted[1])
		pen.finish()
		if wanted[0] < 1.0:
			lids.append(PuppetPen.lid_of(_pieces(pen)[1][2]))
		else:
			assert_eq(_pieces(pen).size(), 0, "a line")
	assert_almost_eq(lids[0].x, -1.0, 0.01, "wide open")
	assert_gt(lids[1].x, lids[0].x)
	assert_almost_eq(lids[1].y, 0.0, 0.01)
	assert_almost_eq(lids[2].y, 0.5, 0.01)
	assert_almost_eq(lids[3].y, -0.5, 0.01)


## What costs is working out poses: standing and blinking, fewer than walking.
func test_who_stands_still_costs_less_than_who_walks() -> void:
	var puppet := _person()
	puppet.position = Vector2(100, 100)
	var asked := {}
	for walks: bool in [false, true]:
		puppet.moving = walks
		var count := 0
		for i in 1800:
			puppet._process(FRAME)
			if puppet.waiting:
				count += 1
				puppet.waiting = false
				puppet.show_pose()
				PuppetStage._waiting.clear()
		asked[walks] = count
	gut.p(asked)
	assert_gt(asked[false], 200)
	assert_lt(asked[false], asked[true] * 0.8)


# --- What happens in the world -----------------------------------------------------

func _unit(at: Vector2, type := PLAYER, local := false) -> EntityView:
	_guid += 1
	var view := EntityView.new()
	view.setup({"guid": _guid, "type": type, "template_id": 0, "name": "Alba", "x": at.x, "y": at.y, "facing": 0,
		"race_id": 1, "class_id": 1, "faction": 1, "speed": 4.0}, local)
	add_child_autofree(view)
	view.set_process(false)
	return view


func _views(units: Array) -> Dictionary:
	var views := {}
	for unit: EntityView in units:
		views[unit.guid] = unit
	return views


## A whole round of looking around, and a bit more.
func _look_around(attention: Attention, views: Dictionary, target := 0) -> void:
	for i in ceili(Attention.ROUND / FRAME) * 2 + 4:
		attention.advance(FRAME, views, target)


func _bearing(unit: EntityView) -> float:
	return unit.puppet().gaze.bearing()


func test_they_look_at_who_moves_near_them() -> void:
	var still := _unit(Vector2(10, 10))
	var other := _unit(Vector2(10, 12))
	var walker := _unit(Vector2(13, 10), CREATURE)
	var views := _views([still, other, walker])
	var attention := Attention.new()
	_look_around(attention, views)
	assert_false(still.puppet().gaze.is_watching(), "nothing happens: they wander")
	walker.puppet().moving = true
	_look_around(attention, views)
	assert_true(still.puppet().gaze.is_watching())
	assert_almost_eq(_bearing(still), PI / 2, 0.01, "to its right on screen")
	assert_true(other.puppet().gaze.is_watching())
	assert_false(walker.puppet().gaze.is_watching(), "nobody looks at himself")


func test_what_is_far_away_is_not_noticed() -> void:
	var still := _unit(Vector2(10, 10))
	var walker := _unit(Vector2(10 + Attention.REACH + 1.0, 10))
	walker.puppet().moving = true
	_look_around(Attention.new(), _views([still, walker]))
	assert_false(still.puppet().gaze.is_watching())


func test_who_comes_closer_is_noticed_before_who_leaves() -> void:
	var still := _unit(Vector2(10, 10))
	var leaves := _unit(Vector2(8, 10))
	var comes := _unit(Vector2(12.5, 10))
	for walker: EntityView in [leaves, comes]:
		walker.puppet().moving = true
		walker.puppet().travel = Vector2.LEFT
	_look_around(Attention.new(), _views([still, leaves, comes]))
	assert_almost_eq(_bearing(still), PI / 2, 0.01)


func test_who_speaks_goes_before_who_moves() -> void:
	var still := _unit(Vector2(10, 10))
	var walker := _unit(Vector2(11, 10))
	var speaker := _unit(Vector2(6, 10))
	walker.puppet().moving = true
	var attention := Attention.new()
	attention.speaks(speaker.guid)
	_look_around(attention, _views([still, walker, speaker]))
	assert_almost_eq(_bearing(still), -PI / 2, 0.01)


func test_ours_looks_at_its_target() -> void:
	var us := _unit(Vector2(10, 10), PLAYER, true)
	var other := _unit(Vector2(10, 11))
	var target := _unit(Vector2(10 - Attention.REACH * 1.5, 10), CREATURE)
	_look_around(Attention.new(), _views([us, other, target]), target.guid)
	assert_almost_eq(_bearing(us), -PI / 2, 0.01)
	assert_false(other.puppet().gaze.is_watching(), "the target is only ours")


func test_the_dead_do_not_look() -> void:
	var dead := _unit(Vector2(10, 10))
	var walker := _unit(Vector2(11, 10))
	dead.set_dead(true)
	walker.puppet().moving = true
	_look_around(Attention.new(), _views([dead, walker]))
	assert_false(dead.puppet().gaze.is_watching())


func test_who_leaves_the_world_in_the_middle_of_a_round_is_forgotten() -> void:
	var units := [_unit(Vector2(10, 10)), _unit(Vector2(11, 10)), _unit(Vector2(12, 10))]
	for unit: EntityView in units:
		unit.puppet().moving = true
	var views := _views(units)
	var attention := Attention.new()
	attention.advance(FRAME, views, 0)
	views.erase(units[1].guid)
	views.erase(units[2].guid)
	_look_around(attention, views)
	assert_false(units[0].puppet().gaze.is_watching())


## A crowd in the same place: each one compares itself with a few, not with all.
func test_a_crowd_does_not_compare_all_with_all() -> void:
	var units := []
	for i in 80:
		units.append(_unit(Vector2(10 + i % 9 * 0.4, 10 + i / 9 * 0.4)))
		units[-1].puppet().moving = true
	var attention := Attention.new()
	var views := _views(units)
	var most := 0
	for i in 60:
		attention.advance(FRAME, views, 0)
		most = maxi(most, attention.compared)
	var start := Time.get_ticks_usec()
	for i in 120:
		attention.advance(FRAME, views, 0)
	gut.p("a crowd of 80: %d us a frame" % ((Time.get_ticks_usec() - start) / 120))
	assert_gt(most, 0)
	assert_lt(most, 80 * 80 / 10, "in a frame")


func test_the_world_tells_them() -> void:
	var world := WorldView.new()
	add_child_autofree(world)
	var fields := {"type": PLAYER, "template_id": 0, "name": "Alba", "x": 5.0, "y": 5.0, "facing": 0,
		"race_id": 1, "class_id": 1, "faction": 1, "speed": 4.0, "guid": 901}
	var still := world.create_entity(fields, false)
	var speaker := world.create_entity(fields.merged({"guid": 902, "x": 8.0}, true), false)
	world.attention.speaks(speaker.guid)
	for i in 60:
		world._process(FRAME)
	assert_true(still.puppet().gaze.is_watching())


## From the message of the server to the eyes, with the real world screen.
func test_who_says_something_out_loud_is_looked_at() -> void:
	var session := preload("res://tests/support/world_session.gd").new(self)
	var screen: Node = await session.start()
	var line := {"message_id": 5, "chat_type": Opcodes.ChatMsgType.CHAT_MSG_FACTION, "channel_id": 0, "sender_guid": 77,
		"sender_name": "Tello", "sender_flags": 0, "language_garbled": 0, "text": "Hola"}
	session.receive(Opcodes.SMSG_MESSAGECHAT, line)
	assert_false(screen.view.attention._speaking.has(77), "that one can be far away")
	line["chat_type"] = Opcodes.ChatMsgType.CHAT_MSG_SAY
	session.receive(Opcodes.SMSG_MESSAGECHAT, line)
	assert_true(screen.view.attention._speaking.has(77))
	session.stop()
