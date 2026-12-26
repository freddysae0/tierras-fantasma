extends GutTest
## Titles, reputation, leaderboards, statistics, privacy and channels against
## the simulated server (hermandades-fama-y-privacidad.md, S2-S5).

const WorldSession := preload("res://tests/support/world_session.gd")
const UiAudit := preload("res://dev/ui_audit.gd")

var session: RefCounted
var screen: Node
var hud: Hud
var window: FameWindow
var fame: FameController
var privacy: PrivacyController


func before_each() -> void:
	get_tree().root.size = Vector2i(960, 540)
	session = WorldSession.new(self)
	screen = await session.start()
	hud = screen.hud
	window = hud.extras.fame_window
	fame = screen.systems.fame
	privacy = screen.systems.privacy
	Game.world.poll()


func after_each() -> void:
	session.stop()


func _texts(node: Node) -> String:
	var all: Array[String] = []
	for c in node.find_children("*", "Label", true, false) + node.find_children("*", "Button", true, false):
		if not c.is_queued_for_deletion() and c.is_visible_in_tree():
			all.append(tr(c.text))
	return "\n".join(all)


func _button(node_name: String) -> BaseButton:
	for b: BaseButton in hud.find_children(node_name + "*", "BaseButton", true, false):
		if not b.is_queued_for_deletion():
			return b
	return null


## The mock is asked again without waiting for the rhythm of the server.
func _in_a_hurry() -> void:
	fame._board_request = PacedRequest.new(-1000)
	fame._title_request = PacedRequest.new(-1000)


func test_a_title_goes_before_or_after_the_name_and_with_its_gender() -> void:
	assert_eq(FameController.titled("Aldara", 4, 1), "Escudera Aldara")
	assert_eq(FameController.titled("Bran", 2, 0), "Bran, el Trazamapas")
	assert_eq(FameController.titled("Bran", 0, 0), "Bran")
	assert_eq(FameController.titled("Bran", 9999, 0), "Bran", "one that we do not know")


func test_a_title_is_chosen_and_left() -> void:
	window.open()
	_button("Title_2").pressed.emit()
	Game.world.poll()
	assert_eq(fame.active_title, 2)
	assert_true(_texts(window).contains("Peña, "))
	_in_a_hurry()
	_button("Title_0").pressed.emit()
	Game.world.poll()
	assert_eq(fame.active_title, 0)


func test_the_title_of_another_is_read_over_the_head() -> void:
	var other: EntityView
	for guid: int in screen.view.views:
		if screen.view.views[guid].fields["name"] == "Bruma":
			other = screen.view.views[guid]
	session.receive(Opcodes.SMSG_TITLE_CHANGED, {"character_guid": other.guid, "title_id": 1, "show_in_chat": 1})
	assert_true(other._name_label.text.begins_with("Veteran"), other._name_label.text)
	assert_true(other._name_label.text.ends_with(" Bruma"))
	session.receive(Opcodes.SMSG_TITLE_CHANGED, {"character_guid": other.guid, "title_id": 0, "show_in_chat": 0})
	assert_eq(other._name_label.text, "Bruma")


func test_the_leaderboards_turn_pages_and_change_side() -> void:
	_in_a_hurry()
	window.open()
	window.go_to(FameWindow.Tab.BOARDS)
	Game.world.poll()
	assert_true(_texts(window).contains("1. Jugador A"))
	assert_true(_texts(window).contains("41"), "our own place")
	assert_true((_button("PageBack") as Button).disabled)
	_button("PageNext").pressed.emit()
	Game.world.poll()
	assert_true(_texts(window).contains("26. Jugador A"))
	assert_true((_button("PageNext") as Button).disabled, "it was not full")
	_button("Side_2").pressed.emit()
	Game.world.poll()
	assert_eq(fame.wanted, {"board": 0, "faction_side": 2, "page": 0})


func test_an_old_answer_does_not_cover_what_is_being_looked_at() -> void:
	_in_a_hurry()
	fame.look_at_board(1, 0, 0)
	fame.look_at_board(2, 0, 0)
	session.receive(Opcodes.SMSG_LEADERBOARD, {"result": 0, "board": 1, "faction_side": 0, "page": 0, "season_id": 0, "computed_at": 0, "own_rank": 0, "own_value": 0, "rows": []})
	assert_eq(fame.board, {})


func test_the_statistics_are_all_there() -> void:
	window.open()
	window.go_to(FameWindow.Tab.STATISTICS)
	Game.world.poll()
	assert_eq(fame.statistics.size(), Opcodes.StatisticId.size())
	assert_true(_texts(window).contains(tr("FAME_STAT_DEATHS")))


func test_the_reputation_is_read_by_tiers() -> void:
	assert_eq(FameWindow.tier_of(3000)["name"], "Amigo")
	assert_eq(FameWindow.tier_of(2999)["name"], "Neutral")
	assert_eq(FameWindow.progress_of(3500), [500, 6000] as Array[int])
	assert_eq(FameWindow.progress_of(-42000), [0, 36000] as Array[int])
	assert_eq(FameWindow.progress_of(42999), [999, 1000] as Array[int])


func test_one_faction_is_watched_from_the_hud() -> void:
	var asked := []
	Game.mock_server.overrides[Opcodes.CMSG_SET_WATCHED_FACTION] = func(f: Dictionary, _c: Dictionary) -> Array:
		asked.append(f["faction_id"])
		return []
	window.open()
	window.go_to(FameWindow.Tab.REPUTATION)
	var bar := hud.extras.watched_faction
	assert_false(bar.visible)
	_button("Watch_2").pressed.emit()
	Game.world.poll()
	assert_true(bar.visible)
	assert_true(_texts(bar).contains("Hondaveta"))
	session.receive(Opcodes.SMSG_REPUTATION_UPDATE, {"faction_id": 2, "delta": 50, "standing": 1300, "tier": 3})
	assert_true(_texts(bar).contains("1300"))
	_button("Watch_2").pressed.emit()
	Game.world.poll()
	assert_false(bar.visible)
	assert_eq(asked, [2, 0])


func test_the_boxes_say_what_the_server_has() -> void:
	hud.extras.privacy_window.open()
	var offline: CheckBox = _button("Privacy_%d" % PrivacyController.Option.APPEAR_OFFLINE)
	assert_false(offline.button_pressed)
	offline.button_pressed = true
	Game.world.poll()
	assert_eq(privacy.options[PrivacyController.Option.APPEAR_OFFLINE], 1)
	var chronicle: CheckBox = _button("Privacy_%d" % PrivacyController.Option.CHRONICLE)
	chronicle.button_pressed = true
	Game.world.poll()
	assert_eq(privacy.options[PrivacyController.Option.CHRONICLE], 1)
	# The server does not accept it: the box goes back.
	Game.mock_server.overrides[Opcodes.CMSG_SET_PRIVACY] = func(_f: Dictionary, _c: Dictionary) -> Array:
		return [[Opcodes.SMSG_PRIVACY, {"hide_public": 1, "hide_ingame": 0}]]
	var hide: CheckBox = _button("Privacy_%d" % PrivacyController.Option.HIDE_INGAME)
	hide.button_pressed = true
	Game.world.poll()
	assert_false(hide.button_pressed)
	assert_true((_button("Privacy_%d" % PrivacyController.Option.HIDE_PUBLIC) as CheckBox).disabled)


func test_a_box_never_shows_what_the_server_does_not_have() -> void:
	var option := PrivacyController.Option.CHRONICLE
	hud.extras.privacy_window.open()
	privacy._chronicle = PacedRequest.new(100)
	var box: CheckBox = _button("Privacy_%d" % option)
	box.button_pressed = true
	assert_true(box.disabled, "on its way")
	Game.world.poll()
	assert_true(box.button_pressed and box.disabled, "too soon to change our mind")
	privacy.set_option(option, false)
	assert_true(box.button_pressed, "what has not gone out is not shown")
	await wait_seconds(0.6)
	assert_false(box.disabled)
	box.button_pressed = false
	Game.world.poll()
	assert_eq(privacy.options[option], 0)


func test_the_channel_of_the_faction_is_not_one_to_join() -> void:
	hud.extras.privacy_window.open()
	assert_null(_button("Channel_%d" % ChatController.CHANNEL_FACTION))


func test_the_statistics_are_asked_for_again_if_nobody_answers() -> void:
	var asked := []
	Game.mock_server.overrides[Opcodes.CMSG_STATISTICS_QUERY] = func(_f: Dictionary, _c: Dictionary) -> Array:
		asked.append(1)
		return []
	fame._statistics_request = PacedRequest.new(100)
	fame.ask_statistics()
	Game.world.poll()
	await wait_seconds(0.6)
	Game.world.poll()
	assert_gt(asked.size(), 1)


func test_the_channels_are_left_and_joined() -> void:
	hud.extras.privacy_window.open()
	var trade: CheckBox = _button("Channel_%d" % ChatController.CHANNEL_TRADE)
	assert_true(trade.button_pressed)
	trade.button_pressed = false
	Game.world.poll()
	assert_eq(privacy.channels[ChatController.CHANNEL_TRADE], false)
	session.receive(Opcodes.SMSG_CHANNEL_NOTIFY, {"notify": Opcodes.ChatChannelNotify.CHANNEL_NOT_MEMBER, "channel_id": ChatController.CHANNEL_TRADE, "zone_id": 0})
	var said := hud.errors.get_children().map(func(l: Label) -> String: return l.text)
	assert_has(said, "No estás en el canal Comercio. Puedes entrar desde «Privacidad y canales».")
	trade.button_pressed = true
	Game.world.poll()
	assert_eq(privacy.channels[ChatController.CHANNEL_TRADE], true)


func test_every_tab_reads_well() -> void:
	screen.death.state = DeathController.State.ALIVE
	hud.extras.announcer._waiting.clear()
	quests_know_everybody()
	for tab: int in FameWindow.Tab.values():
		_in_a_hurry()
		window.open()
		window.go_to(tab)
		Game.world.poll()
		await _audit("FameWindow", str(tab))
	window.close()
	hud.extras.privacy_window.open()
	await _audit("PrivacyWindow", "privacy")
	screen.quests.watch(3)
	await _audit("WatchedFaction", "watched")


func quests_know_everybody() -> void:
	session.receive(Opcodes.SMSG_REPUTATION_LIST, {"watched_faction_id": 0,
		"factions": range(1, 11).map(func(id: int) -> Dictionary: return {"faction_id": id, "standing": -6000 + id * 4000, "flags": 0})})


func _audit(where: String, state: String) -> void:
	for i in 4:
		await get_tree().process_frame
	assert_eq(UiAudit.audit(get_tree().root).filter(func(p: Dictionary) -> bool: return p["where"].contains(where)), [], state)


func test_a_timer_that_rings_early_does_not_leave_a_box_blocked() -> void:
	var request := PacedRequest.new(100)
	request.ask(func() -> void: pass)
	var waits := []
	request.when_free(func() -> void: waits.append(request.wait_ms()))
	request.restart()
	await wait_seconds(0.2)
	request.restart()  # the timer rings before the server listens again
	await wait_seconds(0.8)
	assert_eq(waits, [0], "called once, and only when it can go out")
