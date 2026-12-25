extends GutTest
## S56 and S57 (calidad-del-juego.md): the chat shows whole lines, and each
## income once.

const WorldSession := preload("res://tests/support/world_session.gd")

var session: RefCounted
var hud: Hud
var chat: ChatFrame


func before_each() -> void:
	get_tree().root.size = Vector2i(960, 540)  # without a window it is square
	session = WorldSession.new(self)
	hud = (await session.start()).hud
	hud.layer = 200  # the mouse would go to the interface of GUT
	chat = hud.chat_frame


func after_each() -> void:
	session.stop()


func test_new_lines_never_leave_half_a_line() -> void:
	for i in 24:
		hud.system_line("Línea %d%s" % [i, " que no cabe en una sola línea de la ventana y sigue en la de abajo" if i % 3 == 0 else ""])
		await wait_process_frames(3)
		_assert_whole_lines("line %d" % i)
	assert_true(_is_at_the_end())


func test_the_wheel_goes_line_by_line() -> void:
	await _fill()
	var seen := {}
	for i in 8:
		await _wheel(MOUSE_BUTTON_WHEEL_UP)
		_assert_whole_lines("up %d" % i)
		seen[chat._log.get_v_scroll_bar().value] = true
	assert_gt(seen.size(), 4, "it moves")
	for i in 40:
		await _wheel(MOUSE_BUTTON_WHEEL_DOWN)
	_assert_whole_lines("down")
	assert_true(_is_at_the_end())


func test_dragging_the_bar() -> void:
	await _fill()
	var bar := chat._log.get_v_scroll_bar()
	for value in range(0, int(bar.max_value), 5):
		bar.value = value
		await wait_process_frames(1)
		_assert_whole_lines("bar at %d" % value)


func test_with_the_line_to_write_open() -> void:
	await _fill()
	chat.open_input()
	await wait_process_frames(3)
	_assert_whole_lines("open")
	assert_true(_is_at_the_end(), "the last line is still there")
	hud.system_line("Otra más")
	await wait_process_frames(3)
	_assert_whole_lines("a new one")
	await _wheel(MOUSE_BUTTON_WHEEL_UP)
	_assert_whole_lines("wheel")
	chat._on_submit("")
	await wait_process_frames(3)
	_assert_whole_lines("closed")


func test_money_is_written_once_wherever_it_comes_from() -> void:
	# Loot: the server sends the notice of the loot and the new balance.
	session.receive(Opcodes.SMSG_MONEY_UPDATE, _income(21, Opcodes.MoneyReasonCode.MONEY_LOOT))
	session.receive(Opcodes.SMSG_LOOT_MONEY_NOTIFY, {"amount": 21, "shared": 0})
	assert_eq(_income_lines(), ["Recibes 21\ue002."])
	session.receive(Opcodes.SMSG_MONEY_UPDATE, _income(30, Opcodes.MoneyReasonCode.MONEY_VENDOR_SELL))
	session.receive(Opcodes.SMSG_MONEY_UPDATE, _income(150, Opcodes.MoneyReasonCode.MONEY_QUEST))
	session.receive(Opcodes.SMSG_MONEY_UPDATE, _income(150, Opcodes.MoneyReasonCode.MONEY_QUEST))
	assert_eq(_income_lines(), ["Recibes 21\ue002.", "Recibes 30\ue002.", "Recibes 1\ue001 50\ue002.", "Recibes 1\ue001 50\ue002."])
	var paid := _income(30, Opcodes.MoneyReasonCode.MONEY_VENDOR_BUY)
	paid["delta_negative"] = 1
	session.receive(Opcodes.SMSG_MONEY_UPDATE, paid)
	assert_eq(_income_lines().size(), 4, "paying is not an income")


func _income(amount: int, reason: int) -> Dictionary:
	return {"money": 5000, "delta": amount, "delta_negative": 0, "reason": reason}


func _income_lines() -> Array:
	return chat._lines["system"].map(func(l: Dictionary) -> String: return l["text"]).filter(func(t: String) -> bool: return t.begins_with("Recibes"))


func _fill() -> void:
	for i in 30:
		hud.system_line("Línea %d" % i)
	await wait_process_frames(3)


func _is_at_the_end() -> bool:
	var bar := chat._log.get_v_scroll_bar()
	return bar.value + bar.page >= chat._log.get_content_height() - 1.0


## Every line is all inside the window or all outside.
func _assert_whole_lines(when: String) -> void:
	var text := chat._log
	var top := text.get_v_scroll_bar().value if text.get_v_scroll_bar().visible else 0.0
	var cut := []
	for i in text.get_line_count():
		var start := text.get_line_offset(i) - top
		var end := start + text.get_line_height(i)
		if (start < -0.5 and end > 0.5) or (start < text.size.y - 0.5 and end > text.size.y + 0.5):
			cut.append([i, start, end, text.size.y])
	assert_eq(cut, [], when)


func _wheel(button: MouseButton) -> void:
	for pressed in [true, false]:
		var event := InputEventMouseButton.new()
		event.button_index = button
		event.pressed = pressed
		event.factor = 1.0
		event.position = chat._log.get_global_rect().get_center()
		event.global_position = event.position
		get_viewport().push_input(event, true)
	await wait_process_frames(2)
