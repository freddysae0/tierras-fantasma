extends GutTest
## The class trainer (06, R5) as the player lives it: talk, choose "Quiero
## aprender", learn a spell, see it in the spellbook and use it.

const WorldSession := preload("res://tests/support/world_session.gd")
const UiAudit := preload("res://dev/ui_audit.gd")
const TO_LEARN := 1006  # Postura de baluarte, level 11, on ourselves
const PRICE := 1210

var session: RefCounted
var screen: Node
var hud: Hud
var trainer: Dictionary


func before_each() -> void:
	get_tree().root.size = Vector2i(960, 540)  # without a window it is square
	session = WorldSession.new(self)
	screen = await session.start()
	hud = screen.hud
	hud.layer = 200  # the clicks would go to the interface of GUT
	trainer = Game.mock_server.npcs.filter(func(n: Dictionary) -> bool: return n.get("trainer", false))[0]
	# He gives a quest too, and it comes first until it is done.
	Game.world.conn["character"]["quest_done"] = true
	screen.quests.query_status(trainer["guid"])
	Game.world.poll()


func after_each() -> void:
	session.stop()


func test_the_trainer_shows_what_it_teaches_and_why_not() -> void:
	await _open_trainer()
	assert_eq(_texts(), [
		"Grito de mesnada · 90\ue002 · aprendido",
		"Carga · 2\ue001 50\ue002 · aprendido",
		"Desjarretar · 4\ue001 90\ue002 · aprendido",
		"Golpe de pomo · 8\ue001 10\ue002 · aprendido",
		"Postura de baluarte · 12\ue001 10\ue002",
		"Provocar · 16\ue001 90\ue002 · requiere nivel 13",
		"Remate · 36\ue001 10\ue002 · requiere nivel 19",
	])
	assert_eq(_rows().map(func(b: Button) -> bool: return b.disabled), [true, true, true, true, false, true, true])
	assert_eq(UiAudit.audit(get_tree().root).filter(func(p: Dictionary) -> bool: return "TrainerWindow" in str(p["where"])), [])


func test_learning_a_spell_and_using_it() -> void:
	await _open_trainer()
	assert_false(screen.spells.known.has(TO_LEARN))
	var money: int = screen.economy.money
	assert_true(await _click(_rows()[4]))
	await wait_process_frames(4)
	assert_true(screen.spells.known.has(TO_LEARN))
	assert_eq(hud.trainer_window._status.text, "TRAINER_BUY_OK")
	assert_eq(_texts()[4], "Postura de baluarte · 12\ue001 10\ue002 · aprendido")
	assert_true(_rows()[4].disabled)
	assert_eq(screen.economy.money, money - PRICE)
	hud.trainer_window.close()

	hud.spellbook_window.open()
	await wait_process_frames(3)
	var book: Array = hud.spellbook_window._list.find_children("*", "Label", true, false).map(func(l: Label) -> String: return l.text)
	assert_eq(book.filter(func(t: String) -> bool: return t.begins_with("Postura de baluarte")).size(), 1)
	hud.spellbook_window.close()

	watch_signals(screen.spells)
	var slot := hud.action_bar._ids.find(TO_LEARN)
	assert_true(await _click(hud.action_bar.get_child(slot)))
	await wait_process_frames(4)
	assert_signal_emitted_with_parameters(screen.spells, "cast_ended", [TO_LEARN, true])


func test_without_money_it_says_so_and_teaches_nothing() -> void:
	Game.world.conn["character"]["money"] = PRICE - 1
	await _open_trainer()
	await _click(_rows()[4])
	await wait_process_frames(4)
	assert_eq(hud.trainer_window._status.text, "TRAINER_BUY_NOT_ENOUGH_MONEY")
	assert_false(screen.spells.known.has(TO_LEARN))
	assert_eq(Game.world.conn["character"]["money"], PRICE - 1)
	hud.trainer_window.close()
	await _open_trainer()
	assert_eq(hud.trainer_window._status.text, "", "the message was about the last visit")


func _open_trainer() -> void:
	var feet: Vector2 = screen.view.views[trainer["guid"]].tile_position()
	screen._right_click(feet + Vector2(0, -0.5))
	await wait_process_frames(4)
	assert_true(hud.gossip_window.visible)
	var option: Button = hud.gossip_window._options.get_children().back()
	assert_eq(option.text, "Quiero aprender.")
	assert_true(await _click(option))
	await wait_process_frames(4)
	assert_true(hud.trainer_window.visible)


func _rows() -> Array:
	return hud.trainer_window._list.get_children().filter(func(n: Node) -> bool: return not n.is_queued_for_deletion())


func _texts() -> Array:
	return _rows().map(func(b: Button) -> String: return b.text)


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
	if is_instance_valid(button):
		button.pressed.disconnect(mark)
	return reached[0]
