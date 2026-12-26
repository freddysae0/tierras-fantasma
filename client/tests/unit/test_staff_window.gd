extends GutTest
## The panel to test the game (F4): only for the staff, and what it writes.

const WorldSession := preload("res://tests/support/world_session.gd")

var session: RefCounted
var screen: Node
var window: StaffWindow
var said: Array = []


func before_each() -> void:
	session = WorldSession.new(self)
	screen = await session.start()
	window = screen.hud.staff_window
	said = []
	Game.mock_server.overrides[Opcodes.CMSG_MESSAGECHAT] = func(f: Dictionary, _conn: Dictionary) -> Array:
		said.append(f["text"])
		return []


func after_each() -> void:
	session.stop()


func _f4() -> void:
	var event := InputEventKey.new()
	event.physical_keycode = KEY_F4
	event.keycode = KEY_F4
	event.pressed = true
	screen.hud.handle_key(event)


func _press(button: String) -> void:
	(window.find_child(button, true, false) as Button).pressed.emit()
	Game.world.poll()


func test_only_the_staff_opens_it() -> void:
	_f4()
	assert_false(window.visible)
	Game.session["access_level"] = 3
	_f4()
	assert_true(window.visible)


func test_the_buttons_write_the_commands() -> void:
	for button in ["ImmortalOn", "Speed4", "Back"]:
		_press(button)
	assert_eq(said, [".inmortal on", ".velocidad 4", ".volver"])
	said.clear()
	var level: int = window._level()
	_press("Level5")
	assert_eq(said, [".dar nivel Peña %d panel de pruebas" % (level + 5)])


func test_every_zone_has_somewhere_to_go() -> void:
	assert_gt(window._zones.item_count, 35)
	for i in window._zones.item_count:
		window._zones.select(i)
		window._fill_places()
		assert_gt(window._by_zone[window._zones.get_selected_id()].size(), 0)
	window._zones.select(0)
	window._fill_places()
	await get_tree().process_frame
	(window._places.get_child(0) as Button).pressed.emit()
	Game.world.poll()
	assert_string_starts_with(said[0], ".tele ")
