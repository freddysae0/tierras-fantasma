extends GutTest
## S72: the hands of the multiplayer game (dev/group_player.gd): its clicks
## are mouse events that go through the interface, as those of a player.

const GroupPlayer := preload("res://dev/group_player.gd")
const LootPlayer := preload("res://dev/loot_player.gd")  # nothing else loads it in the tests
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


# --- Entering with three clients at once: nothing is in time ----------------------

## The hands alone, without starting a game.
class Hands extends GroupPlayer:
	func _ready() -> void:
		pass

	func _process(_delta: float) -> void:
		pass


func _hands() -> Node:
	var hands := Hands.new()
	add_child_autofree(hands)
	return hands


func _button(disabled: bool) -> Button:
	var layer := CanvasLayer.new()
	layer.layer = 60
	add_child_autofree(layer)
	var button := Button.new()
	button.name = "SlowButton"
	button.text = "Entrar"
	button.position = Vector2(100, 100)
	button.disabled = disabled
	layer.add_child(button)
	return button


func test_a_button_is_pressed_when_the_server_lets_it() -> void:
	var button := _button(true)
	watch_signals(button)
	get_tree().create_timer(0.4).timeout.connect(func() -> void: button.disabled = false)
	assert_true(await _hands().press_when_ready("SlowButton", 5.0))
	assert_signal_emit_count(button, "pressed", 1)


func test_a_button_that_never_is_ready_is_written_down() -> void:
	var button := _button(true)
	watch_signals(button)
	var hands := _hands()
	assert_false(await hands.press_when_ready("SlowButton", 0.3))
	assert_signal_not_emitted(button, "pressed")
	assert_eq(hands.report["problems"][0]["problem"], "button_not_ready")


func test_a_lost_click_is_repeated_and_written_down() -> void:
	var button := _button(false)
	watch_signals(button)
	var cover := Panel.new()
	cover.set_anchors_preset(Control.PRESET_FULL_RECT)
	button.get_parent().add_child(cover)
	get_tree().create_timer(0.4).timeout.connect(cover.hide)
	var hands := _hands()
	assert_true(await hands.press_when_ready("SlowButton", 5.0))
	assert_signal_emit_count(button, "pressed", 1)
	assert_eq(hands.report["problems"][0]["problem"], "click_did_not_reach")


func test_asking_to_attack_counts_even_if_the_server_refuses() -> void:
	assert_false(GroupPlayer.asked_to_attack({"attacks": [], "swing_errors": []}))
	assert_true(GroupPlayer.asked_to_attack({"attacks": [], "swing_errors": ["SWING_CANT_ATTACK"]}))
	assert_true(GroupPlayer.asked_to_attack({"attacks": [900], "swing_errors": []}))
