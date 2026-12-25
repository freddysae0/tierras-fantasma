extends GutTest
## The guild against the simulated server (hermandades-fama-y-privacidad.md, S1).

const WorldSession := preload("res://tests/support/world_session.gd")
const UiAudit := preload("res://dev/ui_audit.gd")

var session: RefCounted
var screen: Node
var hud: Hud
var window: GuildWindow
var guilds: GuildController


func before_each() -> void:
	get_tree().root.size = Vector2i(960, 540)
	session = WorldSession.new(self)
	screen = await session.start()
	hud = screen.hud
	window = hud.extras.guild_window
	guilds = screen.systems.guild
	Game.world.poll()


func after_each() -> void:
	session.stop()


func _found() -> void:
	window.open()
	window._guild_name.text = "Los del Faro"
	_press("GuildFound")


func _press(button_name: String) -> void:
	var button: Button = null
	for b: Button in window.find_children(button_name + "*", "Button", true, false):
		if not b.is_queued_for_deletion():
			button = b
	assert_not_null(button, button_name)
	if button != null:
		button.pressed.emit()
	Game.world.poll()


func _has(button_name: String) -> bool:
	return window.find_children(button_name + "*", "Button", true, false).any(func(b: Button) -> bool: return not b.is_queued_for_deletion() and b.is_visible_in_tree())


func _yes() -> void:
	var dialogs := window.find_children("*", "ConfirmationDialog", true, false).filter(func(d: Node) -> bool: return not d.is_queued_for_deletion())
	assert_eq(dialogs.size(), 1, "it asks first")
	if not dialogs.is_empty():
		dialogs[0].confirmed.emit()
		dialogs[0].hide()
	Game.world.poll()


func _choose(who: String) -> int:
	var guid: int = guilds._find("name", who)["guid"]
	window._choose_member(guid)
	return guid


func _event(event: int, who: String, target: String = "", rank_id: int = 0) -> void:
	session.receive(Opcodes.SMSG_GUILD_EVENT, {"event": event, "name": who, "target_name": target, "rank_id": rank_id})


func test_without_a_guild_one_is_founded() -> void:
	assert_false(guilds.in_guild())
	window.open()
	assert_true(window._outside.visible)
	_found()
	assert_eq(guilds.guild["name"], "Los del Faro")
	assert_true(guilds.is_master())
	assert_true(window._inside.visible)


func test_the_guild_is_asked_for_when_entering() -> void:
	assert_gt(guilds._roster.wait_ms(), 0, "the server does not send it by itself")


func test_inviting_and_being_told_no() -> void:
	_found()
	watch_signals(guilds)
	window._invite_name.text = "Bruma"
	_press("GuildInvite")
	assert_signal_emitted_with_parameters(guilds, "message", ["Has invitado a Bruma a la hermandad.", "gold"])
	guilds.invite("Tello")
	Game.world.poll()
	assert_signal_emitted_with_parameters(guilds, "message", ["Tello no quiere entrar en la hermandad.", "gold"])


func test_an_invitation_asks_first_and_both_answers_go_out() -> void:
	var sent := []
	for opcode: int in [Opcodes.CMSG_GUILD_ACCEPT, Opcodes.CMSG_GUILD_DECLINE]:
		Game.mock_server.overrides[opcode] = func(_f: Dictionary, _c: Dictionary) -> Array:
			sent.append(opcode)
			return []
	for yes: bool in [true, false]:
		session.receive(Opcodes.SMSG_GUILD_INVITE, {"inviter_name": "Leonor", "guild_name": "La Campana Rota", "expires_in_s": 60})
		var dialog: ConfirmationDialog = hud.find_children("*", "ConfirmationDialog", true, false).filter(func(d: Node) -> bool: return not d.is_queued_for_deletion())[0]
		assert_true(dialog.dialog_text.contains("Leonor") and dialog.dialog_text.contains("La Campana Rota"))
		(dialog.confirmed if yes else dialog.canceled).emit()
		dialog.hide()
		Game.world.poll()
	assert_eq(sent, [Opcodes.CMSG_GUILD_ACCEPT, Opcodes.CMSG_GUILD_DECLINE])


func test_the_master_promotes_demotes_and_removes() -> void:
	_found()
	var guid := _choose("Aldonza")
	_press("Promote")
	assert_eq(guilds.member(guid)["rank_id"], 1)
	assert_false(_has("Promote"), "never to our own rank")
	_press("Demote")
	assert_eq(guilds.member(guid)["rank_id"], 2)
	_press("Remove")
	assert_false(guilds.member(guid).is_empty(), "not before saying yes")
	_yes()
	assert_true(guilds.member(guid).is_empty())


func test_passing_the_lead_and_then_leaving() -> void:
	_found()
	assert_false(_has("Leave"), "the master stays")
	_choose("Leonor")
	_press("MakeMaster")
	_yes()
	assert_false(guilds.is_master())
	assert_eq(guilds.my_rank(), 1)
	window._choose_member(window._member)  # nobody chosen: what is about us
	_press("Leave")
	_yes()
	assert_false(guilds.in_guild())
	assert_true(window._outside.visible)


func test_the_message_of_the_day_is_written() -> void:
	_found()
	window._motd_edit.text = "Hoy, mazmorra."
	_press("GuildMotdSave")
	assert_true(window._motd.text.contains("Hoy, mazmorra."))


func test_ranks_are_changed_added_and_deleted() -> void:
	_found()
	window.go_to(GuildWindow.Tab.RANKS)
	window._choose_rank(4)
	(window.find_child("Right_%d" % GuildController.Right.INVITE, true, false) as CheckBox).button_pressed = true
	window._rank_name.text = "Novato"
	_press("SaveRank")
	assert_eq(guilds.rank(4)["name"], "Novato")
	assert_eq(guilds.rank(4)["rights"], 0x13)
	_press("AddRank")
	assert_eq(guilds.guild["ranks"].size(), 6)
	window._choose_rank(5)
	_press("DeleteRank")
	assert_eq(guilds.guild["ranks"].size(), 5)
	window._choose_rank(3)
	assert_false(_has("DeleteRank"), "only the last one")
	window._choose_rank(0)
	assert_false(_has("SaveRank"), "nobody changes the one of the master")


func test_a_newcomer_is_offered_nothing_that_the_server_would_refuse() -> void:
	watch_signals(guilds)
	guilds.answer_invite(true)
	Game.world.poll()
	assert_signal_emitted_with_parameters(guilds, "message", ["Has entrado en la hermandad.", "gold"])
	window.open()
	_choose("Aldonza")
	for what in ["Promote", "Demote", "Remove", "MakeMaster", "GuildInvite", "GuildMotdSave"]:
		assert_false(_has(what), what)
	assert_true(_has("Whisper"))


func test_a_rank_with_more_rights_than_ours_cannot_be_changed() -> void:
	_found()
	guilds.member(1)["rank_id"] = 1
	guilds.rank(1)["rights"] = GuildController.Right.MANAGE_RANKS | 3
	assert_false(guilds.can_edit_rank(2), "it can invite and we cannot")
	assert_true(guilds.can_edit_rank(3))


func test_an_answer_about_ourselves_has_no_name() -> void:
	watch_signals(guilds)
	session.receive(Opcodes.SMSG_SOCIAL_RESULT, {"command": Opcodes.SocialCommand.SOCIAL_CMD_GUILD_ACCEPT, "result": Opcodes.SocialResult.SOCIAL_ALREADY_IN_GUILD, "name": ""})
	assert_signal_emitted_with_parameters(guilds, "message", ["Ya estás en una hermandad.", "error"])


func test_the_news_of_the_others_keep_the_list_right() -> void:
	_found()
	_event(Opcodes.GuildEvent.GUILD_EVENT_OFFLINE, "Leonor")
	assert_eq(guilds._find("name", "Leonor")["online"], 0)
	_event(Opcodes.GuildEvent.GUILD_EVENT_ONLINE, "Tello")
	assert_eq(guilds._find("name", "Tello")["online"], 1)
	_event(Opcodes.GuildEvent.GUILD_EVENT_LEFT, "Tello", "Tello")
	assert_true(guilds._find("name", "Tello").is_empty())
	watch_signals(guilds)
	_event(Opcodes.GuildEvent.GUILD_EVENT_REMOVED, "Leonor", "Peña")
	assert_false(guilds.in_guild())
	assert_signal_emitted_with_parameters(guilds, "message", ["Te han echado de la hermandad.", "gold"])


func test_an_error_is_told_once_and_in_the_words_of_a_guild() -> void:
	var said := []
	guilds.message.connect(func(text: String, _t: String) -> void: said.append(text))
	screen.systems.social.message.connect(func(text: String, _t: String) -> void: said.append(text))
	session.receive(Opcodes.SMSG_SOCIAL_RESULT, {"command": Opcodes.SocialCommand.SOCIAL_CMD_GUILD_CREATE, "result": Opcodes.SocialResult.SOCIAL_COOLDOWN, "name": ""})
	assert_eq(said.size(), 1)
	assert_true(said[0].contains("hermandad"), said[0])
	session.receive(Opcodes.SMSG_SOCIAL_RESULT, {"command": Opcodes.SocialCommand.SOCIAL_CMD_GUILD_ROSTER, "result": Opcodes.SocialResult.SOCIAL_NOT_IN_GUILD, "name": ""})
	assert_eq(said.size(), 1, "the player had not asked")


func test_the_roster_is_not_asked_for_faster_than_the_server_takes_it() -> void:
	var asked := []
	Game.mock_server.overrides[Opcodes.CMSG_GUILD_ROSTER] = func(_f: Dictionary, _c: Dictionary) -> Array:
		asked.append(1)
		return []
	guilds._roster = PacedRequest.new(200)
	for i in 4:
		guilds.ask_roster()
	Game.world.poll()
	assert_eq(asked.size(), 1)
	await wait_seconds(0.8)
	Game.world.poll()
	assert_eq(asked.size(), 2, "the three that had to wait are one")


func test_it_reads_well_in_every_state() -> void:
	screen.death.state = DeathController.State.ALIVE
	hud.extras.announcer._waiting.clear()
	window.open()
	await _audit("without a guild")
	_found()
	_choose("Aldonza")
	await _audit("members")
	window.go_to(GuildWindow.Tab.RANKS)
	window._choose_rank(2)
	await _audit("ranks")


func _audit(state: String) -> void:
	for i in 4:
		await get_tree().process_frame
	assert_eq(UiAudit.audit(get_tree().root).filter(func(p: Dictionary) -> bool: return p["where"].contains("GuildWindow")), [], state)
