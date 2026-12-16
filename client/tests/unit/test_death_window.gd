extends GutTest
## S41: the death window can always be seen and pressed, whatever else is open.

const WorldSession := preload("res://tests/support/world_session.gd")

var session: RefCounted
var screen: Node
var hud: Hud
var panel: Control


func before_each() -> void:
	get_tree().root.size = Vector2i(960, 540)  # without a window it is square
	session = WorldSession.new(self)
	screen = await session.start()
	hud = screen.hud
	hud.layer = 200  # the clicks would go to the interface of GUT
	panel = hud.get_node("DeathPanel")


func after_each() -> void:
	session.stop()


func test_dying_with_the_menu_open() -> void:
	hud.menu.visible = true
	await wait_process_frames(3)
	screen.death._change_state(DeathController.State.DEAD)
	await wait_process_frames(3)
	await _assert_release_works()


func test_opening_the_menu_when_dead() -> void:
	screen.death._change_state(DeathController.State.DEAD)
	await wait_process_frames(3)
	hud.menu.visible = true
	await wait_process_frames(3)
	var menu := hud.menu.get_global_rect()
	assert_false(menu.intersects(panel.get_global_rect()), "each one can be read: %s %s" % [menu, panel.get_global_rect()])
	assert_true(Rect2(0, 0, 960, 540).encloses(menu))
	for button: Button in hud.menu.find_children("*", "Button", true, false):
		if button.name != "Quit" and button.name != "Logout":
			assert_true(await _click(button), "menu: %s" % button.name)
			hud.options_window.close()
			hud.help_window.close()
			hud.menu.visible = true
			await wait_process_frames(2)
	await _assert_release_works()


func test_every_window_stays_under_it() -> void:
	screen.death._change_state(DeathController.State.DEAD)
	for window in hud.get_children().filter(func(n: Node) -> bool: return n is GameWindow):
		window.open()
		await wait_process_frames(2)
		window.position = panel.position
		window.move_to_front()  # as a click on it does
		await wait_process_frames(2)
		assert_true(await _click(hud._release), str(window.name))
		screen.death.state = DeathController.State.DEAD
		window.visible = false


func test_the_menu_goes_back_to_the_centre_when_alive() -> void:
	hud.menu.visible = true
	await wait_process_frames(3)
	var before := hud.menu.get_global_rect()
	screen.death._change_state(DeathController.State.DEAD)
	await wait_process_frames(3)
	screen.death._change_state(DeathController.State.ALIVE)
	await wait_process_frames(3)
	assert_eq(hud.menu.get_global_rect(), before)


func _assert_release_works() -> void:
	assert_true(panel.visible)
	assert_false(hud.menu.get_global_rect().intersects(panel.get_global_rect()), "the menu does not cover it")
	assert_true(await _click(hud._release), "Release receives the click")


## A real click where the button is: false if something covers it.
func _click(button: Button) -> bool:
	var reached := [false]
	var mark := func() -> void: reached[0] = true
	button.pressed.connect(mark)
	for pressed in [true, false]:
		var event := InputEventMouseButton.new()
		event.button_index = MOUSE_BUTTON_LEFT
		event.pressed = pressed
		event.position = button.get_global_rect().get_center()
		event.global_position = event.position
		get_viewport().push_input(event, true)
		await get_tree().process_frame
	button.pressed.disconnect(mark)
	return reached[0]
