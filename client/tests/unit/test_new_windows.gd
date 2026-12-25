extends GutTest
## T5, points 7 and 8: talents, group, friends, professions, trade, mail and
## achievements against the simulated server, and the first hints
## (juego-completo.md, S6 and S7).

const WorldSession := preload("res://tests/support/world_session.gd")
const UiAudit := preload("res://dev/ui_audit.gd")

var session: RefCounted
var screen: Node
var hud: Hud
var extras: HudExtras


func before_each() -> void:
	get_tree().root.size = Vector2i(960, 540)
	Settings.set_value("ui", "hints", true)
	Settings.set_value("ui", "hints_seen", "")
	session = WorldSession.new(self)
	screen = await session.start()
	hud = screen.hud
	extras = hud.extras


func after_each() -> void:
	session.stop()
	Settings.set_value("ui", "hints", true)
	Settings.set_value("ui", "hints_seen", "")


func _poll() -> void:
	Game.world.poll()


func _press_key(key: Key) -> void:
	var event := InputEventKey.new()
	event.physical_keycode = key
	event.keycode = key
	event.pressed = true
	hud.handle_key(event)


func _texts(node: Node) -> String:
	var all: Array[String] = []
	for c in node.find_children("*", "Label", true, false) + node.find_children("*", "Button", true, false):
		if not c.is_queued_for_deletion() and c.is_visible_in_tree():
			all.append(tr(c.text))
	return "\n".join(all)


func _button(node: Node, text: String) -> Button:
	for b: Button in node.find_children("*", "Button", true, false):
		if not b.is_queued_for_deletion() and tr(b.text) == text:
			return b
	return null


func _companion() -> int:
	for guid in screen.view.views:
		if screen.view.views[guid].fields["name"] == "Bruma":
			return guid
	return 0


func test_each_window_has_its_key_and_esc_closes_it() -> void:
	var taken := {}
	for action in SettingsStore.DEFAULTS["keys"]:
		var key: int = SettingsStore.DEFAULTS["keys"][action]
		assert_false(taken.has(key), "%s and %s" % [action, taken.get(key, "")])
		taken[key] = action
		assert_ne(tr("KEY_" + action.to_upper()), "KEY_" + action.to_upper())
	for action: String in HudExtras.WINDOW_KEYS:
		var window: GameWindow = extras.get(HudExtras.WINDOW_KEYS[action])
		_press_key(SettingsStore.DEFAULTS["keys"][action])
		assert_true(window.visible, action)
		_press_key(KEY_ESCAPE)
		assert_false(window.visible, action)
	assert_false(hud.menu.visible)


func test_the_new_windows_read_well() -> void:
	screen.death.state = DeathController.State.ALIVE
	extras.announcer._waiting.clear()
	Game.world.send_fields(Opcodes.CMSG_GROUP_INVITE, {"name": "Bruma"})
	Game.world.send_fields(Opcodes.CMSG_INITIATE_TRADE, {"target_guid": _companion()})
	screen.systems.mail.open(5)
	_poll()
	extras.trade_window.visible = false
	extras.mail_window.visible = false
	for window: GameWindow in [extras.talents_window, extras.group_window, extras.friends_window, extras.professions_window, extras.trade_window,
			extras.mail_window, extras.achievements_window, extras.dungeon_window, hud.options_window]:
		window.open()
		for i in 4:
			await get_tree().process_frame
		assert_eq(UiAudit.audit(get_tree().root).filter(func(p: Dictionary) -> bool: return p["where"].contains("/Hud/")), [], window.name)
		window.visible = false


func test_a_talent_is_chosen_and_the_locked_rows_say_so() -> void:
	extras.talents_window.open()
	var window := extras.talents_window
	assert_eq(window.chosen(0), -1)
	var first: Button = window.find_child("Talent_0_1", true, false)
	assert_false(first.disabled)
	if TalentsWindow.rows_of(1).size() > 1:
		assert_true((window.find_child("Talent_1_0", true, false) as Button).disabled, "we are 12, not 20")
	first.pressed.emit()
	_poll()
	assert_eq(window.chosen(0), 1)
	assert_eq(window._status.text, "TALENT_OK")


func test_the_names_of_the_talents_are_read_whole_in_every_class() -> void:
	var cut: Array[String] = []
	for class_id in range(1, 11):
		for row: Array in TalentsWindow.rows_of(class_id):
			for id in row:
				var talent: String = SpellState.info(int(id))["name"]
				if extras.talents_window.fitting(talent) != talent:
					cut.append(talent)
	assert_eq(cut, [] as Array[String])


func test_the_new_windows_leave_the_chat_and_the_action_bar_in_sight() -> void:
	for window: GameWindow in [extras.talents_window, extras.trade_window, extras.achievements_window, extras.dungeon_window]:
		GameWindow._positions.erase(window.name)
		window.open()
		for i in 4:
			await get_tree().process_frame
		var rect := window.get_global_rect()
		for part: Control in [hud.chat_frame, hud.action_bar]:
			assert_false(rect.intersects(part.get_global_rect()), "%s %s over %s %s" % [window.name, rect, part.name, part.get_global_rect()])
		window.visible = false


func test_the_group_shows_the_companion_and_is_left() -> void:
	extras.group_window.open()
	extras.group_window._name.text = "Bruma"
	_button(extras.group_window, tr("GROUP_INVITE")).pressed.emit()
	_poll()
	assert_eq(extras.party_frames.get_child_count(), 1)
	assert_true(_texts(extras.group_window).contains("Bruma"))
	assert_true(screen.systems.social.is_leader())
	watch_signals(extras.party_frames)
	assert_gt(extras.party_frames.health_of(_companion()), 0.0, "it is in sight")
	assert_eq(extras.party_frames.health_of(999), -1.0, "too far to know")
	var click := InputEventMouseButton.new()
	click.button_index = MOUSE_BUTTON_LEFT
	click.pressed = true
	extras.party_frames.get_child(0).gui_input.emit(click)
	assert_eq(hud.target_frame.guid, _companion())
	extras.group_window._leave.pressed.emit()
	_poll()
	assert_eq(extras.party_frames.get_child_count(), 0)
	assert_false(screen.systems.social.in_group())


func test_who_does_not_lead_cannot_invite_nor_throw_out() -> void:
	Game.world.send_fields(Opcodes.CMSG_GROUP_ACCEPT, {})
	_poll()
	extras.group_window.open()
	assert_false(screen.systems.social.is_leader())
	assert_false(extras.group_window._invite_row.visible)
	assert_null(_button(extras.group_window, tr("GROUP_UNINVITE")))


func test_an_invitation_asks_first() -> void:
	var answers := []
	Game.mock_server.overrides[Opcodes.CMSG_GROUP_ACCEPT] = func(_f: Dictionary, _c: Dictionary) -> Array:
		answers.append("yes")
		return []
	session.receive(Opcodes.SMSG_GROUP_INVITE, {"inviter_name": "Leonor", "expires_in_s": 60})
	var dialogs := hud.find_children("*", "ConfirmationDialog", true, false)
	assert_eq(dialogs.size(), 1)
	assert_true(dialogs[0].dialog_text.contains("Leonor"))
	dialogs[0].confirmed.emit()
	_poll()
	assert_eq(answers, ["yes"])


func test_friends_come_and_go() -> void:
	extras.friends_window.open()
	assert_true(_texts(extras.friends_window).contains("Leonor"))
	extras.friends_window._name.text = "Bruma"
	_button(extras.friends_window, tr("FRIENDS_ADD")).pressed.emit()
	_poll()
	assert_eq(screen.systems.social.friends.size(), 3)
	screen.systems.social.remove_friend(5003)
	_poll()
	assert_eq(screen.systems.social.friends.size(), 2)
	extras.friends_window._name.text = "Nadie"
	_button(extras.friends_window, tr("FRIENDS_ADD")).pressed.emit()
	_poll()
	var said := hud.errors.get_children().map(func(l: Label) -> String: return l.text)
	assert_has(said, "No hay nadie que se llame Nadie.")


func test_a_trade_from_the_proposal_to_the_deal() -> void:
	var trade: TradeController = screen.systems.trade
	watch_signals(trade)
	trade.propose(_companion())
	_poll()
	assert_true(extras.trade_window.visible, "we proposed it: no question")
	assert_true(trade.can_accept())
	var item: Dictionary = hud.inventory.slots.values()[0]
	hud.bags_window.trade_window.add_item(item)
	_poll()
	assert_eq(trade.item_in("my_items", 0)["item_entry"], item["item_id"])
	assert_false(trade.can_accept(), "it has just changed: time to look at it")
	trade._unlock_at = 0
	trade.accept()
	_poll()
	assert_false(extras.trade_window.visible)
	assert_signal_emitted_with_parameters(trade, "message", ["TRADE_COMPLETE", true])


func test_someone_else_s_trade_asks_first() -> void:
	session.receive(Opcodes.SMSG_TRADE_STATUS, {"trade_id": 4, "status": Opcodes.TradeStatus.TRADE_PROPOSED, "reason": 0, "other_guid": _companion()})
	assert_false(extras.trade_window.visible)
	assert_eq(hud.find_children("*", "ConfirmationDialog", true, false).size(), 1)


func test_the_mail_is_read_and_emptied() -> void:
	session.receive(Opcodes.SMSG_NEW_MAIL, {"unread": 2})
	assert_true(extras._mail_note.visible)
	var mail: MailController = screen.systems.mail
	mail.open(5)
	_poll()
	assert_true(extras.mail_window.visible)
	assert_true(_texts(extras.mail_window).contains(tr("MAIL_BREACH_REWARD")))
	mail.take_money(1)
	_poll()
	assert_eq(mail.mails[0]["money"], 0)
	assert_not_null(_button(extras.mail_window, tr("MAIL_DELETE")), "empty: it can be thrown away")
	mail.delete(1)
	_poll()
	assert_eq(mail.mails.size(), 1)
	assert_eq(MailController.text_of("mail.something_new"), tr("MAIL_UNKNOWN_SUBJECT"), "never a key on screen")


func test_a_recipe_can_be_made_with_what_we_carry() -> void:
	extras.professions_window.open()
	var window := extras.professions_window
	assert_true(_texts(window).contains("Minería · Aprendiz 30/75"))
	var recipe: Dictionary = ProfessionController.recipes_of(1)[0]
	assert_eq(window.possible(recipe), 0, "without ore")
	hud.inventory.slots[Vector2i(0, InventoryState.BACKPACK_START + 9)] = {"item_guid": 9, "item_id": int(recipe["reagents"][0]["item_id"]), "count": int(recipe["reagents"][0]["count"]) * 3, "slot": 0, "durability": 0}
	assert_eq(window.possible(recipe), 3)
	watch_signals(screen.systems.professions)
	screen.systems.professions.craft(int(recipe["recipe_id"]), 1)
	_poll()
	assert_signal_emitted(screen.systems.professions, "crafted")
	assert_eq(screen.systems.professions.skill_of(1), 31)


func test_a_profession_trainer_offers_what_he_teaches() -> void:
	extras.profession_trainer_window.show_trainer(5, 1302)
	var offer := _button(extras.profession_trainer_window, "Herboristería (Aprendiz) · %s" % LootController.format_money(int(ProfessionController.rank(1)["cost"])))
	assert_not_null(offer, _texts(extras.profession_trainer_window))
	offer.pressed.emit()
	_poll()
	assert_true(screen.systems.professions.known.has(2))


func test_an_achievement_is_announced_and_listed() -> void:
	var what: Dictionary = AchievementController.data()["achievements"][1]
	extras.announcer._waiting.clear()
	extras.announcer._now = {}
	session.receive(Opcodes.SMSG_ACHIEVEMENT_EARNED, {"character_guid": 1, "name": "Peña", "achievement_id": int(what["id"]), "earned_at": 1797000000})
	extras.announcer._process(0.01)
	assert_eq(extras.announcer.current()["title"], what["name"])
	assert_true(screen.systems.achievements.done.has(int(what["id"])))
	extras.achievements_window._category = int(what["category_id"])
	extras.achievements_window.open()
	assert_true(_texts(extras.achievements_window).contains(what["name"]))


func test_the_hints_go_one_by_one_as_the_player_does_things() -> void:
	var hints: Hints = screen.systems.hints
	hints.offer("attack", false)
	hints.offer("talk", false)
	assert_eq(hints.current, "move")
	assert_true(extras.hint_panel.visible)
	assert_true(extras.hint_panel._text.text.contains("W, A, S, D"))
	hints.at(screen.player.position + Vector2(3, 0))
	assert_ne(hints.current, "move")
	hints.offer("loot", true)
	assert_eq(hints.current, "loot")
	hints.done("loot")
	assert_eq(hints.current, "")
	hints.offer("loot", false)
	hints.offer("loot", true)
	assert_eq(hints.current, "", "once is enough")


func test_the_hints_can_be_turned_off() -> void:
	extras.hint_panel._show()
	assert_true(extras.hint_panel.visible)
	(extras.hint_panel.find_child("TurnOff", true, false) as Button).pressed.emit()
	assert_false(extras.hint_panel.visible)
	hud.options_window.open()
	assert_false(hud.options_window._checks["hints"].button_pressed)


func test_leaving_the_world_keeps_nothing_of_it_in_memory() -> void:
	var kept: Array[WeakRef] = [weakref(extras), weakref(screen.systems), weakref(screen.systems.social), weakref(screen.systems.places), weakref(screen.systems.marks)]
	extras = null
	session.leave()
	await get_tree().process_frame
	for i in kept.size():
		assert_null(kept[i].get_ref(), "number %d" % i)
