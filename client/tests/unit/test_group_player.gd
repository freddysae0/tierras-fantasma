extends GutTest
## S72: the hands of the multiplayer game (dev/group_player.gd): its clicks
## are mouse events that go through the interface, as those of a player.

const GroupPlayer := preload("res://dev/group_player.gd")
const WorldSession := preload("res://tests/support/world_session.gd")
const DEER := 900

var session: RefCounted
var world: Node
var _gut_window: CanvasLayer  # it covers the screen and would take the clicks


func before_each() -> void:
	_gut_window = get_tree().root.find_child("GutLayer", true, false)
	if _gut_window != null:
		_gut_window.hide()
	session = WorldSession.new(self)
	world = await session.start()
	var at: Vector2 = world.player.position + Vector2(3, 1)
	session.receive(Opcodes.SMSG_OBJECT_CREATE, WorldSession.creature(DEER, 900, at.x, at.y))
	await wait_process_frames(3)


func after_each() -> void:
	session.stop()
	if _gut_window != null:
		_gut_window.show()


func test_a_right_click_attacks_the_creature_under_it() -> void:
	GroupPlayer.click_on(world, DEER, MOUSE_BUTTON_RIGHT)
	assert_eq([world.hud.target_frame.guid, world.combat.selection], [DEER, DEER])


func test_a_left_click_selects_it() -> void:
	GroupPlayer.click_on(world, DEER, MOUSE_BUTTON_LEFT)
	assert_eq(world.hud.target_frame.guid, DEER)


func test_a_window_on_top_takes_the_click() -> void:
	var cover := Panel.new()
	cover.set_anchors_preset(Control.PRESET_FULL_RECT)
	var layer := CanvasLayer.new()
	layer.layer = 50
	layer.add_child(cover)
	add_child_autofree(layer)
	await wait_process_frames(2)
	GroupPlayer.click_on(world, DEER, MOUSE_BUTTON_RIGHT)
	assert_eq(world.hud.target_frame.guid, 0)


func test_the_view_is_where_it_was_after_the_click() -> void:
	var before := get_viewport().canvas_transform
	GroupPlayer.click_on(world, DEER, MOUSE_BUTTON_RIGHT)
	assert_eq(get_viewport().canvas_transform, before)


func test_who_is_what_for_whom() -> void:
	assert_eq(GroupPlayer.expected_tone(1, 1), "green")
	assert_eq(GroupPlayer.expected_tone(1, 2), "red")
	assert_eq(GroupPlayer.expected_tone(2, 1), "red")
