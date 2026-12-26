extends "res://dev/group_player.gd"
## One of the two clients of the social game (--play-mode=social,
## tools/jugar.ps1 -Social): A founds a guild, B is invited. Everything goes
## through the buttons of the windows, against the real server; each one
## writes down what it sees (hermandades-fama-y-privacidad.md, S1-S5, S7).
## Never exported.

const PAIR := ["A", "B"]
const GUILD := "Los del Faro"
## Rhythm of the public channels (14, R24) and how long who leaves a guild waits
## in these servers (tools/jugar.ps1 -Social; a day in the real ones, 15, R34).
const CHANNEL_WAIT := 10.5
const REJOIN_WAIT := 21.0
const FACTION := 1  # Puerto Borondón: known by both


func _run() -> void:
	if not await _register() or not await _create():
		await _finish("enter_failed")
		return
	_world_since = Time.get_ticks_msec()
	if not await _met("in_world") or PAIR.any(sync.is_gone):
		await _finish("somebody_missing")
		return
	await _log_out()
	sync.post("out_social")  # level, money, titles and place
	await _wait_posts("placed_social", [PREPARER], 90.0)
	if not await _enter():
		await _finish("could_not_enter_again")
		return
	await _met("in_social")
	await _wait_for(func() -> bool: return _sees(_other()), 20.0)
	_listen()
	await _guild_is_founded_and_joined()
	await _guild_life()
	await _chat()
	await _friends_and_privacy()
	await _fame()
	await _come_back()
	await _guild_ends()
	await _finish("done")


func _other() -> String:
	return "B" if role == "A" else "A"


func _name_of(who: String) -> String:
	return sync.read("self", who).get("name", "")


func _met(step_name: String) -> bool:
	return await _meet(step_name, 90.0, PAIR)


func _systems() -> WorldSystems:
	return _world().systems


func _extras() -> HudExtras:
	return _world().hud.extras


func _guilds() -> GuildController:
	return _systems().guild


## What everybody says, kept to look at it later.
var _said: Array[String] = []

func _listen() -> void:
	_world().hud.chat.line_added.connect(func(line: Dictionary) -> void: _said.append(line["text"]))
	_guilds().message.connect(func(text: String, _t: String) -> void: _said.append(text))
	_systems().privacy.message.connect(func(text: String, _t: String) -> void: _said.append(text))


func _heard_say(text: String) -> bool:
	return _said.any(func(s: String) -> bool: return s.contains(text))


## Waits for something to be true, and writes it down.
func _expect(number: int, spec: String, what: String, condition: Callable, timeout: float = 15.0) -> void:
	check(number, spec, what, await _wait_for(condition, timeout), {})


func _open(window: GameWindow) -> void:
	if not window.visible:
		window.open()
	await _wait(0.4)


## Presses the button of a window whose name starts like that. The lists are
## rebuilt when something comes from the server: a click that does not arrive
## is tried again.
func _use(window: GameWindow, button_name: String) -> bool:
	for i in 5:
		for b: BaseButton in window.find_children(button_name + "*", "BaseButton", true, false):
			if b.is_queued_for_deletion() or b.disabled or not b.is_visible_in_tree():
				continue
			for parent in _parents(b):
				if parent is ScrollContainer:
					parent.ensure_control_visible(b)
			await get_tree().process_frame
			if is_instance_valid(b) and await click(b):
				return true
			break
		await _wait(0.5)
	problem("button_not_used", {"button": button_name})
	return false


static func _parents(node: Node) -> Array[Node]:
	var all: Array[Node] = []
	while node.get_parent() != null:
		node = node.get_parent()
		all.append(node)
	return all


## Answers the question on screen.
func _answer(yes: bool) -> bool:
	var open := func() -> Array:
		return _world().hud.find_children("*", "ConfirmationDialog", true, false).filter(func(d: Node) -> bool: return d.visible and not d.is_queued_for_deletion())
	if not await _wait_for(func() -> bool: return not open.call().is_empty(), 15.0):
		problem("nobody_asked", {})
		return false
	var dialog: ConfirmationDialog = open.call()[0]
	await shot("question")
	(dialog.get_ok_button() if yes else dialog.get_cancel_button()).pressed.emit()
	await _wait(0.3)
	return true


func _choose_member(window: GuildWindow, who: String) -> void:
	window.go_to(GuildWindow.Tab.MEMBERS)
	window._member = 0
	await _use(window, "Member_%d" % _guids[who])
	await _wait(0.3)


func _rank_of(who: String) -> int:
	return _guilds().member(_guids[who]).get("rank_id", -1)


# --- The script ------------------------------------------------------------------

func _guild_is_founded_and_joined() -> void:
	var window := _extras().guild_window
	await _open(window)
	await shot("guild_none")
	if role == "A":
		window._guild_name.text = GUILD
		await _use(window, "GuildFound")
		await _expect(1, "S1", "founded", func() -> bool: return _guilds().is_master() and _guilds().guild["name"] == GUILD)
		for time in 2:
			window._invite_name.text = _name_of("B")
			await _use(window, "GuildInvite")
			await _met("answered_%d" % time)
			if time == 0:
				await _expect(1, "S1", "told_that_they_refused", func() -> bool: return _heard_say(tr("GUILD_DECLINED").format({"name": _name_of("B")})))
	else:
		for time in 2:
			await _answer(time == 1)
			await _met("answered_%d" % time)
			if time == 0:
				check(1, "S1", "still_outside", not _guilds().in_guild(), {})
	await _expect(1, "S1", "both_in_the_list", func() -> bool: return _guilds().in_guild() and _guilds().guild["members"].size() == 2, 20.0)
	await _met("in_guild")


func _guild_life() -> void:
	var window := _extras().guild_window
	await _open(window)
	if role == "A":
		window._motd_edit.text = "Hoy, a la Brecha."
		await _use(window, "GuildMotdSave")
	await _expect(2, "S1", "message_of_the_day", func() -> bool: return _guilds().guild["motd"] == "Hoy, a la Brecha.")
	await _met("motd")
	var last: int = _guilds().guild["ranks"].size() - 1
	check(2, "S1", "joins_with_the_last_rank", _rank_of("B") == last, {"rank": _rank_of("B")})
	for turn: Array in [["Promote", last - 1], ["Demote", last]]:
		if role == "A":
			await _choose_member(window, "B")
			await _use(window, turn[0])
		await _expect(2, "S1", turn[0].to_lower(), func() -> bool: return _rank_of("B") == turn[1])
		await _met(turn[0])
	if role == "A":
		await shot("guild_members")
		window.go_to(GuildWindow.Tab.RANKS)
		window._choose_rank(last)
		await _wait(0.3)
		(window.find_children("Right_%d*" % GuildController.Right.INVITE, "CheckBox", true, false).back() as CheckBox).button_pressed = true
		window._rank_name.text = "Grumete"
		await _use(window, "SaveRank")
	await _expect(2, "S1", "rank_changed", func() -> bool: return _guilds().rank(last).get("name", "") == "Grumete" and _guilds().rank(last)["rights"] & GuildController.Right.INVITE != 0, 20.0)
	await _met("rank_changed")
	if role == "B":
		check(2, "S1", "new_right_is_offered", _guilds().can(GuildController.Right.INVITE), {})
	if role == "A":
		await shot("guild_ranks")
		await _use(window, "AddRank")
	await _expect(2, "S1", "rank_added", func() -> bool: return _guilds().guild["ranks"].size() == last + 2, 20.0)
	await _met("rank_added")
	if role == "A":
		window._rank = -1
		window._choose_rank(last + 1)
		await _wait(0.3)
		await _use(window, "DeleteRank")
	await _expect(2, "S1", "rank_deleted", func() -> bool: return _guilds().guild["ranks"].size() == last + 1, 20.0)
	await _met("rank_deleted")
	window.close()


func _say(text: String) -> void:
	_world().hud.chat.submit(text)
	await _wait(1.5)  # the server limits how fast one writes


func _chat() -> void:
	if role == "A":
		await _say("/g faro en la niebla")
	await _expect(3, "S4", "guild_chat", func() -> bool: return _heard_say("faro en la niebla"))
	await _met("guild_chat")
	if role == "A":
		_systems().social.invite(_name_of("B"))
	else:
		await _answer(true)
	await _wait_for(func() -> bool: return _systems().social.in_group(), 10.0)
	await _met("grouped")
	if role == "B":
		await _say("/p remos arriba")
	await _expect(3, "S4", "group_chat", func() -> bool: return _heard_say("remos arriba"))
	await _met("group_chat")
	var window := _extras().privacy_window
	var privacy := _systems().privacy
	await _expect(3, "S4", "in_the_channels", func() -> bool: return privacy.channels.get(ChatController.CHANNEL_LFG, false))
	var box := "Channel_%d" % ChatController.CHANNEL_LFG
	if role == "B":
		await _open(window)
		await _use(window, box)
		await _expect(3, "S4", "left_the_channel", func() -> bool: return not privacy.channels[ChatController.CHANNEL_LFG])
	await _met("channel_left")
	if role == "A":
		await _say("/4 busco remeros")
	await _met("said_in_channel")
	await _wait(1.0)
	if role == "B":
		check(3, "S4", "does_not_hear_it", not _heard_say("busco remeros"), {})
		await _say("/4 no estoy")
		await _expect(3, "S4", "told_not_in_channel", func() -> bool: return _heard_say(tr("CHANNEL_NOT_MEMBER").get_slice("{", 0)))
		await _use(window, box)
		await _expect(3, "S4", "joined_the_channel", func() -> bool: return privacy.channels[ChatController.CHANNEL_LFG])
	else:
		check(3, "S4", "hears_itself", _heard_say("busco remeros"), {})
	await _met("channel_joined")
	if role == "A":
		await _wait(CHANNEL_WAIT)
		await _say("/4 faltan dos manos")
	await _expect(3, "S4", "hears_it_again", func() -> bool: return _heard_say("faltan dos manos"), 25.0)
	await _met("channel_heard")


func _friends_and_privacy() -> void:
	var social := _systems().social
	social.add_friend(_name_of(_other()))
	await _met("befriended")
	var online := func() -> bool:
		return social.friends.any(func(f: Dictionary) -> bool: return f["guid"] == _guids[_other()] and f["online"] == 1)
	if role == "A":
		await _expect(4, "S3", "sees_the_friend", online)
	await _met("friend_seen")
	var window := _extras().privacy_window
	if role == "B":
		await _open(window)
		for option: int in [PrivacyController.Option.APPEAR_OFFLINE, PrivacyController.Option.CHRONICLE, PrivacyController.Option.HIDE_INGAME]:
			await _use(window, "Privacy_%d" % option)
			await _expect(4, "S3", "option_%d" % option, func() -> bool: return _systems().privacy.options[option] == 1)
		await shot("privacy")
		window.close()
	await _met("hidden")
	if role == "A":
		await _expect(4, "S3", "friend_looks_offline", func() -> bool: return not online.call())
	await _met("looked_offline")


func _fame() -> void:
	var window := _extras().fame_window
	var fame := _systems().fame
	await _open(window)
	if role == "A":
		check(5, "S2", "has_titles", fame.titles.size() == 2, {"titles": fame.titles})
		await _use(window, "Title_2")
		await _expect(5, "S2", "title_chosen", func() -> bool: return fame.active_title == 2)
		await shot("titles")
	else:
		await _expect(5, "S2", "sees_the_title", _reads_the_title)
		await shot("title_seen")
	await _met("titled")
	await _use(window, "Tab_%d" % FameWindow.Tab.REPUTATION)
	await _expect(5, "S5", "has_reputation", func() -> bool: return _world().quests.reputation.has(FACTION))
	if role == "B":
		await _use(window, "Watch_%d" % FACTION)
		await _expect(5, "S5", "watched", func() -> bool: return _extras().watched_faction.visible)
	await shot("reputation")
	await _use(window, "Tab_%d" % FameWindow.Tab.STATISTICS)
	await _expect(5, "S2", "statistics", func() -> bool: return fame.statistics.size() == Opcodes.StatisticId.size())
	await shot("statistics")
	await _use(window, "Tab_%d" % FameWindow.Tab.BOARDS)
	for board: String in Opcodes.LeaderboardBoard:
		await _use(window, board.to_pascal_case())
		await _expect(5, "S2", "leaderboard_" + board.to_lower(), func() -> bool:
			return fame.board.get("result", -1) == Opcodes.LeaderboardResult.LEADERBOARD_OK and fame.board["board"] == Opcodes.LeaderboardBoard[board])
	await _use(window, "Side_1")
	await _expect(5, "S2", "leaderboard_of_a_side", func() -> bool: return fame.board.get("faction_side", 0) == 1)
	await shot("leaderboard")
	window.close()
	await _met("famed")


func _reads_the_title() -> bool:
	return _sees("A") and String(_view_of("A")._name_label.text).begins_with(_name_of("A") + ", ")


## B goes out and comes back: what it had chosen is still there, and it reads
## the title that A chose before.
func _come_back() -> void:
	if role == "B":
		await _log_out()
		sync.post("b_left")
		await _enter()
		await _wait(1.0)
		_listen()
		var privacy := _systems().privacy
		for option: int in PrivacyController.Option.values():
			await _expect(6, "S3", "kept_option_%d" % option, func() -> bool: return privacy.options[option] == 1)
		await _expect(6, "S5", "kept_watched", func() -> bool: return _world().quests.watched_faction == FACTION and _extras().watched_faction.visible)
		await _expect(6, "S2", "late_arrival_reads_the_title", _reads_the_title)
		await _expect(6, "S1", "guild_is_there", func() -> bool: return _guilds().in_guild() and _guilds().guild["name"] == GUILD)
		await shot("back")
	else:
		await _wait_posts("b_left", ["B"], 60.0)
		await _expect(6, "S1", "member_shown_offline", func() -> bool: return _guilds().member(_guids["B"]).get("online", 1) == 0)
	await _met("came_back")
	if role == "A":
		await _expect(6, "S1", "member_shown_online", func() -> bool: return _guilds().member(_guids["B"]).get("online", 0) == 1)


func _guild_ends() -> void:
	var window := _extras().guild_window
	await _open(window)
	if role == "A":
		await _choose_member(window, "B")
		await _use(window, "Remove")
		await _answer(true)
		await _expect(7, "S1", "removed", func() -> bool: return _guilds().guild["members"].size() == 1)
	else:
		await _expect(7, "S1", "told_that_it_is_out", func() -> bool: return not _guilds().in_guild() and _heard_say(tr("GUILD_YOU_WERE_REMOVED")), 30.0)
	await _met("removed")
	for time in 2:
		if role == "A":
			window._member = 0
			window._invite_name.text = _name_of("B")
			await _use(window, "GuildInvite")
		else:
			await _answer(true)
			if time == 0:
				await _expect(7, "S1", "told_to_wait", func() -> bool: return _heard_say(tr("GUILD_SOCIAL_COOLDOWN")))
				check(7, "S1", "not_in_yet", not _guilds().in_guild(), {})
		await _met("invited_again_%d" % time)
		if time == 0:
			await _wait(REJOIN_WAIT)
	await _expect(7, "S1", "back_in", func() -> bool: return _guilds().in_guild() and _guilds().guild["members"].size() == 2, 20.0)
	await _met("back_in")
	if role == "A":
		check(7, "S1", "master_cannot_leave", not _guilds().can_leave(), {})
		await _choose_member(window, "B")
		await _use(window, "MakeMaster")
		await _answer(true)
	await _expect(7, "S1", "lead_passed", func() -> bool: return _rank_of("B") == GuildController.MASTER and _rank_of("A") == 1)
	await _met("lead_passed")
	if role == "A":
		window._member = 0
		window._rebuild()
		await _use(window, "Leave")
		await _answer(true)
		await _expect(7, "S1", "left", func() -> bool: return not _guilds().in_guild())
	else:
		await _expect(7, "S1", "sees_them_leave", func() -> bool: return _guilds().in_guild() and _guilds().guild["members"].size() == 1, 30.0)
	await _met("left")
	if role == "B":
		window._member = 0
		window._rebuild()
		await _use(window, "Leave")
		await _answer(true)
		await _expect(7, "S1", "disbanded", func() -> bool: return not _guilds().in_guild())
	await _met("ended")
