extends GutTest
## S16 of sistema-12-botin.md: the loot of a group in the client. The rolls
## (need, greed or pass), the loot that is refreshed while it is open, the
## master looter and the four ways of sharing.

const WorldSession := preload("res://tests/support/world_session.gd")
const UiAudit := preload("res://dev/ui_audit.gd")
const ME := 1
const JERKIN := 102  # uncommon
const SWORD := 101  # common
const ORE := 104
const CORPSE := 777

var session: RefCounted
var screen: Node
var hud: Hud
var sent := []  # [opcode, fields] of the requests the test looks at
var _time := 5000


func before_each() -> void:
	get_tree().root.size = Vector2i(960, 540)
	session = WorldSession.new(self)
	screen = await session.start()
	hud = screen.hud
	hud.extras.hint_panel.visible = false
	sent = []
	_time = 5000
	screen.systems.rolls.now = func() -> int: return _time
	for entry in [JERKIN, SWORD, ORE]:
		screen.inventory.template(entry)
	Game.world.poll()


func after_each() -> void:
	session.stop()


func _watch(opcode: int) -> void:
	Game.mock_server.overrides[opcode] = func(f: Dictionary, _conn: Dictionary) -> Array:
		sent.append([opcode, f])
		return []


func _group(more: Dictionary = {}) -> void:
	var g := {"group_id": 1, "leader_guid": ME, "loot_method": Opcodes.LootMethod.LOOT_NEED_GREED, "loot_threshold": 2, "master_guid": 0,
		"members": [_member(ME, "Peña"), _member(50, "Bruma"), _member(51, "Tello"), _member(52, "Leonor"), _member(53, "Gonzalo")]}
	g.merge(more, true)
	session.receive(Opcodes.SMSG_GROUP_LIST, g)


func _member(guid: int, who: String, online: int = 1) -> Dictionary:
	return {"guid": guid, "name": who, "online": online, "level": 12, "class_id": 1}


func _start(roll_id: int, more: Dictionary = {}) -> void:
	var f := {"roll_id": roll_id, "loot_id": 9, "loot_slot": roll_id, "entry": JERKIN, "count": 1, "timeout_ms": 60000, "can_need": 1}
	f.merge(more, true)
	session.receive(Opcodes.SMSG_LOOT_START_ROLL, f)


func _loot(items: Array, money: int = 0, loot_id: int = 9) -> void:
	session.receive(Opcodes.SMSG_LOOT_RESPONSE, {"target_guid": CORPSE, "loot_id": loot_id, "result": Opcodes.LootResult.LOOT_OK, "money": money, "items": items})


func _item(slot: int, entry: int, state: int = Opcodes.LootSlotState.LOOT_SLOT_AVAILABLE, count: int = 1) -> Dictionary:
	return {"loot_slot": slot, "entry": entry, "count": count, "state": state}


func _master_list(loot_id: int = 9) -> void:
	session.receive(Opcodes.SMSG_LOOT_MASTER_LIST, {"loot_id": loot_id, "threshold": 2, "candidates": [{"guid": ME}, {"guid": 50}]})


func _row(roll_id: int) -> Control:
	return hud.extras.roll_panel.row_of(roll_id)


func _press(roll_id: int, button: String) -> void:
	(_row(roll_id).find_child(button, true, false) as Button).pressed.emit()


func _said() -> Array:
	return hud.chat_frame._lines["system"].map(func(l: Dictionary) -> String: return l["text"])


func _button(node: Node, text: String) -> Button:
	for b: Button in node.find_children("*", "Button", true, false):
		if not b.is_queued_for_deletion() and tr(b.text) == text:
			return b
	return null


func _problems() -> Array:
	return UiAudit.audit(get_tree().root).filter(func(p: Dictionary) -> bool: return p["where"].contains("/Hud/"))


# --- Rolls --------------------------------------------------------------------

func test_a_roll_shows_what_is_at_stake_and_the_time_left() -> void:
	assert_false(hud.extras.roll_panel.visible)
	_start(1, {"count": 3})
	var row := _row(1)
	assert_true(hud.extras.roll_panel.visible)
	var item: Label = row.find_child("Item", true, false)
	assert_string_contains(item.text, "Jubón")
	assert_string_contains(item.tooltip_text, "Jubón de cuero curtido ×3")
	assert_eq(item.get_theme_color("font_color"), BagsWindow.quality_color(2))
	assert_not_null((row.find_child("Icon", true, false) as TextureRect).texture)
	assert_eq((row.find_child("Time", true, false) as Label).text, "60 s")
	_time += 18000
	hud.extras.update()
	assert_eq((row.find_child("Time", true, false) as Label).text, "42 s")


func test_choosing_sends_it_once_and_takes_the_row_away() -> void:
	_watch(Opcodes.CMSG_LOOT_ROLL)
	for i in 3:
		_start(i + 1)
	_press(1, "Need")
	_press(2, "Greed")
	_press(3, "Pass")
	screen.systems.rolls.choose(1, Opcodes.LootRollChoice.LOOT_ROLL_PASS)
	Game.world.poll()
	assert_eq(sent.map(func(s: Array) -> Array: return [s[1]["roll_id"], s[1]["choice"]]),
		[[1, Opcodes.LootRollChoice.LOOT_ROLL_NEED], [2, Opcodes.LootRollChoice.LOOT_ROLL_GREED], [3, Opcodes.LootRollChoice.LOOT_ROLL_PASS]])
	assert_false(hud.extras.roll_panel.visible)


func test_need_is_off_for_who_cannot_use_it() -> void:
	_watch(Opcodes.CMSG_LOOT_ROLL)
	_start(1, {"can_need": 0})
	assert_true((_row(1).find_child("Need", true, false) as Button).disabled)
	assert_false((_row(1).find_child("Greed", true, false) as Button).disabled)
	screen.systems.rolls.choose(1, Opcodes.LootRollChoice.LOOT_ROLL_NEED)
	Game.world.poll()
	assert_eq(sent, [])
	assert_not_null(_row(1))


func test_the_same_roll_again_is_the_same_row_with_the_time_that_is_left() -> void:
	_start(1)
	_start(1, {"timeout_ms": 20000})
	assert_eq(screen.systems.rolls.waiting().size(), 1)
	assert_eq((_row(1).find_child("Time", true, false) as Label).text, "20 s")


func test_a_roll_nobody_answers_goes_away_by_itself() -> void:
	_start(1, {"timeout_ms": 1000})
	_start(2)
	_time += 1001
	hud.extras.update()
	assert_null(_row(1))
	assert_not_null(_row(2))
	_time += 60000
	hud.extras.update()
	assert_false(hud.extras.roll_panel.visible)
	# The result still knows what it was about.
	session.receive(Opcodes.SMSG_LOOT_ALL_PASSED, {"roll_id": 1})
	assert_eq(_said().back(), "Todos pasan: Jubón de cuero curtido.")


func test_the_result_takes_the_row_away() -> void:
	_start(1)
	_start(2)
	session.receive(Opcodes.SMSG_LOOT_ALL_PASSED, {"roll_id": 1})
	session.receive(Opcodes.SMSG_LOOT_ROLL_WON, {"roll_id": 2, "winner_guid": 50, "choice": Opcodes.LootRollChoice.LOOT_ROLL_GREED, "number": 7, "by_mail": 0})
	assert_false(hud.extras.roll_panel.visible)
	assert_eq(screen.systems.rolls.rolls.size(), 0, "nothing is kept")


func test_the_chat_tells_who_chose_what_the_numbers_and_who_won() -> void:
	_group()
	_start(1)
	var need := Opcodes.LootRollChoice.LOOT_ROLL_NEED
	var before := _said().size()
	session.receive(Opcodes.SMSG_LOOT_ROLL, {"roll_id": 1, "player_guid": 50, "choice": need, "number": 0})
	session.receive(Opcodes.SMSG_LOOT_ROLL, {"roll_id": 1, "player_guid": 51, "choice": Opcodes.LootRollChoice.LOOT_ROLL_PASS, "number": 0})
	session.receive(Opcodes.SMSG_LOOT_ROLL, {"roll_id": 1, "player_guid": ME, "choice": need, "number": 0})
	session.receive(Opcodes.SMSG_LOOT_ROLL, {"roll_id": 1, "player_guid": 50, "choice": need, "number": 87})
	session.receive(Opcodes.SMSG_LOOT_ROLL, {"roll_id": 1, "player_guid": ME, "choice": need, "number": 12})
	session.receive(Opcodes.SMSG_LOOT_ROLL_WON, {"roll_id": 1, "winner_guid": 50, "choice": need, "number": 87, "by_mail": 1})
	assert_eq(_said().slice(before), ["Bruma elige necesidad: Jubón de cuero curtido.", "Tello pasa: Jubón de cuero curtido.",
		"Eliges necesidad: Jubón de cuero curtido.", "Bruma saca un 87 (necesidad): Jubón de cuero curtido.",
		"Sacas un 12 (necesidad): Jubón de cuero curtido.", "Bruma gana Jubón de cuero curtido. Le llega por correo."])


func test_we_win() -> void:
	_start(1, {"count": 2})
	session.receive(Opcodes.SMSG_LOOT_ROLL_WON, {"roll_id": 1, "winner_guid": ME, "choice": 1, "number": 90, "by_mail": 0})
	assert_eq(_said().back(), "Ganas Jubón de cuero curtido ×2.")
	_start(2)
	session.receive(Opcodes.SMSG_LOOT_ROLL_WON, {"roll_id": 2, "winner_guid": ME, "choice": 1, "number": 90, "by_mail": 1})
	assert_eq(_said().back(), "Ganas Jubón de cuero curtido. Te llega por correo.")


func test_names_come_from_the_group_or_from_who_is_in_sight_and_nothing_breaks_without_them() -> void:
	var bruma: int = 0
	for guid: int in screen.view.views:
		if screen.view.views[guid].fields["name"] == "Bruma":
			bruma = guid
	var won := func(roll_id: int, guid: int) -> void:
		session.receive(Opcodes.SMSG_LOOT_ROLL_WON, {"roll_id": roll_id, "winner_guid": guid, "choice": 1, "number": 90, "by_mail": 0})
	_start(1)
	won.call(1, bruma)
	assert_eq(_said().back(), "Bruma gana Jubón de cuero curtido.")
	won.call(99, 123456)  # one that started before we came back
	assert_eq(_said().back(), "Alguien gana un objeto.")


func test_several_rolls_leave_the_rest_of_the_screen_free() -> void:
	_group()
	for i in 7:
		_start(i + 1, {"entry": JERKIN if i % 2 == 0 else ORE, "count": 20, "can_need": i % 2})
	await wait_process_frames(4)
	var panel: Control = hud.extras.roll_panel
	var rect := panel.get_global_rect()
	assert_gt(rect.size.y, 0.0)
	assert_true(get_tree().root.get_visible_rect().encloses(rect), str(rect))
	for other: Control in [hud.chat_frame, hud.player_frame, hud.target_frame, hud.extras.party_frames, hud.extras.tracker]:
		assert_false(rect.intersects(other.get_global_rect()), "%s %s over %s" % [rect, other.name, other.get_global_rect()])
	assert_not_null(_row(1), "the oldest go first")
	assert_null(_row(7))
	assert_string_contains((panel.find_child("More", true, false) as Label).text, "más")
	assert_eq(_problems(), [])
	for roll: Dictionary in screen.systems.rolls.waiting():
		screen.systems.rolls.choose(roll["roll_id"], Opcodes.LootRollChoice.LOOT_ROLL_PASS)
		if roll["roll_id"] == 5:
			assert_not_null(_row(7), "the next ones take their place")


# --- The open loot ------------------------------------------------------------

func test_what_is_being_rolled_for_cannot_be_taken_and_what_was_won_can() -> void:
	_watch(Opcodes.CMSG_AUTOSTORE_LOOT_ITEM)
	_loot([_item(0, JERKIN, Opcodes.LootSlotState.LOOT_SLOT_ROLLING), _item(1, SWORD, Opcodes.LootSlotState.LOOT_SLOT_ASSIGNED)])
	var rolling: Button = hud.loot_window.find_child("Item_0", true, false)
	assert_true(rolling.disabled)
	assert_string_contains(rolling.text, "se está sorteando")
	var won: Button = hud.loot_window.find_child("Item_1", true, false)
	assert_false(won.disabled)
	won.pressed.emit()
	Game.world.poll()
	assert_eq(sent.size(), 1)
	assert_eq(sent[0][1]["loot_slot"], 1)
	await wait_process_frames(3)
	assert_eq(_problems(), [])


func test_the_same_loot_again_is_a_refresh() -> void:
	watch_signals(screen.loot)
	_loot([_item(0, JERKIN, Opcodes.LootSlotState.LOOT_SLOT_ROLLING)])
	_loot([_item(0, JERKIN)])
	assert_signal_emit_count(screen.loot, "opened", 1)
	assert_signal_emit_count(screen.loot, "changed", 1)
	assert_true(hud.loot_window.visible)
	await wait_process_frames(1)
	assert_false((hud.loot_window.find_child("Item_0", true, false) as Button).disabled)


func test_only_opening_sounds() -> void:
	var sfx := Audio.sfx
	sfx.wait_for_files = true
	var clock := [9000.0]
	sfx.now = func() -> float: return clock[0]
	(screen.get_node("WorldAmbience") as WorldAmbience).sounds.set_ready()
	sfx.stop_all()
	_loot([_item(0, ORE)])
	assert_eq(sfx.playing("loot_open"), 1)
	sfx.stop_all()
	clock[0] += 5.0
	_loot([_item(0, ORE)])
	assert_eq(sfx.playing("loot_open"), 0)
	sfx.wait_for_files = false
	sfx.now = func() -> float: return Time.get_ticks_msec() / 1000.0


func test_a_refresh_that_crosses_our_goodbye_does_not_open_it_again() -> void:
	_watch(Opcodes.CMSG_LOOT)
	_loot([_item(0, ORE)])
	hud.loot_window.close()
	_loot([_item(0, ORE)])
	assert_false(hud.loot_window.visible)
	screen.loot.open(CORPSE)
	_loot([_item(0, ORE)])
	assert_true(hud.loot_window.visible)


# --- Master looter ------------------------------------------------------------

func test_the_master_gives_each_thing_to_who_he_wants() -> void:
	_watch(Opcodes.CMSG_AUTOSTORE_LOOT_ITEM)
	_watch(Opcodes.CMSG_LOOT_MASTER_GIVE)
	_group({"loot_method": Opcodes.LootMethod.LOOT_MASTER, "master_guid": ME})
	_master_list()
	_loot([_item(0, JERKIN), _item(1, ORE)])
	(hud.loot_window.find_child("Item_0", true, false) as Button).pressed.emit()
	Game.world.poll()
	assert_eq(sent, [], "a click only asks to whom")
	var menu: PopupMenu = hud.loot_window.candidates_menu
	assert_true(menu.visible)
	assert_eq(menu.item_count, 2)
	assert_eq(menu.get_item_text(1), "Bruma")
	menu.index_pressed.emit(1)
	menu.hide()
	(hud.loot_window.find_child("Item_1", true, false) as Button).pressed.emit()
	Game.world.poll()
	assert_eq(sent.map(func(s: Array) -> int: return s[0]), [Opcodes.CMSG_LOOT_MASTER_GIVE, Opcodes.CMSG_AUTOSTORE_LOOT_ITEM])
	assert_eq([sent[0][1]["loot_id"], sent[0][1]["loot_slot"], sent[0][1]["target_guid"]], [9, 0, 50])


func test_who_is_no_master_takes_things_as_always() -> void:
	_watch(Opcodes.CMSG_AUTOSTORE_LOOT_ITEM)
	_master_list(8)  # of another corpse
	_loot([_item(0, JERKIN)])
	(hud.loot_window.find_child("Item_0", true, false) as Button).pressed.emit()
	Game.world.poll()
	assert_eq(sent.size(), 1)


func test_the_new_refusals_are_told() -> void:
	for result: int in [Opcodes.LootResult.LOOT_ROLLING, Opcodes.LootResult.LOOT_BAD_TARGET]:
		var key: String = Opcodes.LootResult.find_key(result)
		assert_ne(tr(key), key)
	for method: String in Opcodes.LootMethod:
		assert_ne(tr(method), method)


# --- The group ----------------------------------------------------------------

func test_the_leader_chooses_how_the_loot_is_shared() -> void:
	_watch(Opcodes.CMSG_GROUP_SET_LOOT)
	_group()
	var window: GroupWindow = hud.extras.group_window
	window.open()
	for method in ["Libre", "Por turnos", "Maestro", "Por necesidad"]:
		assert_not_null(_button(window, method), method)
	_button(window, "Maestro").pressed.emit()
	_button(window, "Raro").pressed.emit()
	Game.world.poll()
	assert_eq(sent.map(func(s: Array) -> Dictionary: return s[1]), [
		{"method": Opcodes.LootMethod.LOOT_MASTER, "threshold": 2, "master_guid": ME},
		{"method": Opcodes.LootMethod.LOOT_NEED_GREED, "threshold": 3, "master_guid": 0}])
	sent.clear()
	_group({"loot_method": Opcodes.LootMethod.LOOT_MASTER, "master_guid": ME, "loot_threshold": 4})
	assert_true(_button(window, "Épico").button_pressed)
	(window.find_child("Master_50", true, false) as Button).pressed.emit()
	_button(window, "Poco común").pressed.emit()
	Game.world.poll()
	assert_eq(sent.map(func(s: Array) -> Dictionary: return s[1]), [
		{"method": Opcodes.LootMethod.LOOT_MASTER, "threshold": 4, "master_guid": 50},
		{"method": Opcodes.LootMethod.LOOT_MASTER, "threshold": 2, "master_guid": ME}])
	await wait_process_frames(6)
	assert_eq(_problems(), [])


func test_the_others_only_see_it() -> void:
	_group({"leader_guid": 50, "loot_method": Opcodes.LootMethod.LOOT_MASTER, "master_guid": 51})
	var window: GroupWindow = hud.extras.group_window
	window.open()
	assert_true(_button(window, "Maestro").disabled)
	assert_true(_button(window, "Raro").disabled)
	var master: Button = window.find_child("Master_51", true, false)
	assert_true(master.disabled)
	assert_true(master.button_pressed)


# --- The simulated server -----------------------------------------------------

func test_a_roll_can_be_tried_with_the_simulated_server() -> void:
	Game.world.send_fields(Opcodes.CMSG_GROUP_ACCEPT, {})
	Game.world.poll()
	hud.chat.submit("tirada")
	Game.world.poll()
	var waiting: Array = screen.systems.rolls.waiting()
	assert_gt(waiting.size(), 1)
	var before := _said().size()
	_press(waiting[0]["roll_id"], "Greed")
	Game.world.poll()
	var lines := _said().slice(before)
	assert_true(lines.any(func(l: String) -> bool: return l.begins_with("Eliges codicia")), str(lines))
	assert_true(lines.any(func(l: String) -> bool: return l.contains(" gana") or l.begins_with("Ganas")), str(lines))
