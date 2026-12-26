extends GutTest
## S66: what the quality loop measures is what happens (dev/motion_probe.gd
## and dev/auto_player.gd): no false alarms, and the real ones still seen.

const MotionProbe := preload("res://dev/motion_probe.gd")
const WorldSession := preload("res://tests/support/world_session.gd")
const US := 1
const WOLF := 2
const SPEED := 4.0


## As much of the world screen as the probe looks at: it moves everybody with
## the time of each frame, as the game does.
class FakeWorld extends Node:
	var view := self
	var views := {}
	var player := LocalPlayer.new(Vector2.ZERO, SPEED)
	var my_guid := US
	var stalls: Array = []  # msec that each frame takes
	var kicks := {}  # frame -> [guid, pixels]
	var frame := 0

	func _init() -> void:
		for guid in [US, WOLF]:
			var e := EntityView.new()
			e.fields = {"speed": SPEED}
			views[guid] = e

	func _notification(what: int) -> void:
		if what == NOTIFICATION_PREDELETE:
			for e in views.values():
				e.free()

	func _process(delta: float) -> void:
		for e: EntityView in views.values():
			e.position.x += SPEED * 32.0 * delta
		if kicks.has(frame):
			views[kicks[frame][0]].position.y += kicks[frame][1]
		if not stalls.is_empty():
			OS.delay_msec(stalls[frame % stalls.size()])
		frame += 1


func _measure(stalls: Array, kicks: Dictionary = {}) -> Dictionary:
	var probe: Node = MotionProbe.new()
	add_child_autofree(probe)  # before the world, as the AutoPlayer
	var world := FakeWorld.new()
	world.stalls = stalls
	world.kicks = kicks
	add_child_autofree(world)
	probe.world_now = func() -> Node: return world
	while world.frame < 40:
		await get_tree().process_frame
	return probe.summary()


func test_a_long_frame_followed_by_a_short_one_is_not_a_jump() -> void:
	var found := await _measure([45, 0, 0, 0])
	assert_eq([found["own_jumps"], found["others_jumps"]], [0, 0])


func test_a_real_jump_is_seen_also_among_long_frames() -> void:
	# Never right after a stop: with the computer busy that frame is so long that 30 pixels are a normal step.
	for stalls in [[5], [45, 0, 0, 0]]:
		var found := await _measure(stalls, {22: [US, 30.0], 23: [WOLF, 30.0], 30: [WOLF, -30.0]})
		assert_eq([found["own_jumps"], found["others_jumps"]], [1, 2], str(stalls))


func test_a_stop_is_seen() -> void:
	var found := await _measure([70, 0, 0, 0, 0, 0, 0, 0])
	assert_gte(found["hitches_over_50ms"], 4)


## S72: how one of the others was seen to move.
func test_each_of_the_others_is_followed() -> void:
	var probe: Node = MotionProbe.new()
	add_child_autofree(probe)
	var world := FakeWorld.new()
	world.kicks = {21: [WOLF, 30.0]}
	add_child_autofree(world)
	probe.world_now = func() -> Node: return world
	while world.frame < 40:
		await get_tree().process_frame
	var wolf: Dictionary = probe.others[WOLF]
	assert_eq([wolf["jumps"], wolf["longest_stop_ms"]], [1, 0.0])
	assert_gt(float(wolf["worst_jump"]["pixels"]), 30.0)
	assert_gt(wolf["pixels"], 30.0)
	assert_false(probe.others.has(US))


func test_a_stop_in_the_middle_of_a_walk_is_seen_but_not_the_one_after_it() -> void:
	var probe: Node = MotionProbe.new()
	autofree(probe)
	var world := FakeWorld.new()
	autofree(world)
	for moved in [4.0, 0.0, 0.0, 0.0, 4.0, 0.0, 0.0, 0.0, 0.0, 0.0]:
		probe._compare(world, WOLF, Vector2(moved, 0), 0.1)
	assert_almost_eq(float(probe.others[WOLF]["longest_stop_ms"]), 300.0, 0.1)


func _without_art(type: int, template_id: int, title: String, art: String, put_on: bool) -> bool:
	var f := WorldSession.creature(900, template_id, 5.0, 5.0)
	f.merge({"type": type, "name": title}, true)
	var view := EntityView.new()
	add_child_autofree(view)
	view.setup(f, false, true)  # as in the game: the art comes later
	if art != "":
		view.apply_creature_template({"name": title, "sprite_key": art})
	if put_on:
		view.put_art_on()
	return load("res://dev/auto_player.gd")._is_provisional(view)


func test_who_has_art_or_is_waiting_for_it_is_not_provisional() -> void:
	var node := Opcodes.ObjectType.OBJECT_GAMEOBJECT
	for put_on in [false, true]:
		assert_false(_without_art(node, 1, "Vena de cobre", "", put_on), "node, put on: %s" % put_on)
		assert_false(_without_art(Opcodes.ObjectType.OBJECT_CREATURE, 900, "Lobo", "mob.wolf", put_on), "creature, put on: %s" % put_on)
		assert_false(_without_art(Opcodes.ObjectType.OBJECT_PLAYER, 0, "Ana", "", put_on), "player, put on: %s" % put_on)


func test_who_has_no_art_is_provisional() -> void:
	assert_true(_without_art(Opcodes.ObjectType.OBJECT_GAMEOBJECT, 999, "Cosa rara", "", true))
	assert_true(_without_art(Opcodes.ObjectType.OBJECT_CREATURE, 900, "Bicho", "mob.no_such_art", true))
