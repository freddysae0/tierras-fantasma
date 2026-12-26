extends RefCounted
## The part of the simulated server (--mock) with the guild (15), titles,
## leaderboards, statistics and privacy (20), the chat channels (14) and the
## reputation (16). Like the rest of the mock, it is no second implementation
## of the rules. Never exported.

const GUILD_RANKS := [["Maestre", 0x3FFF], ["Oficial", 0x1FFF], ["Veterano", 0x213], ["Miembro", 0x03], ["Aspirante", 0x03]]
## Whoever is invited accepts, but this one.
const SAYS_NO := "Tello"


func login(c: Dictionary) -> Array:
	var state := _state(c)
	var packets := [[Opcodes.SMSG_KNOWN_TITLES, {"active_title": state["title"], "show_in_chat": state["in_chat"], "titles": state["titles"].map(func(t: int) -> Dictionary: return {"title_id": t})}],
		[Opcodes.SMSG_PRIVACY, state["privacy"]], [Opcodes.SMSG_APPEAR_OFFLINE, {"enabled": state["offline"]}],
		[Opcodes.SMSG_CHRONICLE_OPT_IN, {"enabled": state["chronicle"]}],
		[Opcodes.SMSG_REPUTATION_LIST, {"watched_faction_id": state["watched"], "factions": [{"faction_id": 1, "standing": 3000, "flags": 0}, {"faction_id": 2, "standing": 1250, "flags": 0},
			{"faction_id": 3, "standing": 0, "flags": 0}, {"faction_id": 9, "standing": 21500, "flags": 0}]}]]
	for id: int in PrivacyController.CHANNELS:
		packets.append([Opcodes.SMSG_CHANNEL_NOTIFY, {"notify": Opcodes.ChatChannelNotify.CHANNEL_JOINED, "channel_id": id, "zone_id": 0}])
	return packets


func handle(opcode: int, f: Dictionary, conn: Dictionary) -> Array:
	if not conn.has("character"):
		return []
	var c: Dictionary = conn["character"]
	var state := _state(c)
	match opcode:
		Opcodes.CMSG_SET_TITLE:
			state["title"] = f["title_id"]
			state["in_chat"] = f["show_in_chat"]
			return [[Opcodes.SMSG_SET_TITLE_RESULT, {"result": Opcodes.TitleResult.TITLE_OK, "title_id": f["title_id"]}],
				[Opcodes.SMSG_TITLE_CHANGED, {"character_guid": c["guid"], "title_id": f["title_id"], "show_in_chat": f["show_in_chat"]}]]
		Opcodes.CMSG_LEADERBOARD_QUERY:
			return [[Opcodes.SMSG_LEADERBOARD, _board(c, f)]]
		Opcodes.CMSG_STATISTICS_QUERY:
			return [[Opcodes.SMSG_STATISTICS, {"stats": Opcodes.StatisticId.values().map(func(s: int) -> Dictionary: return {"stat": s, "value": s * 7 + 3})}]]
		Opcodes.CMSG_SET_PRIVACY:
			state["privacy"] = {"hide_public": maxi(state["privacy"]["hide_public"], f["hide_public"]), "hide_ingame": f["hide_ingame"]}
			return [[Opcodes.SMSG_PRIVACY, state["privacy"]]]
		Opcodes.CMSG_SET_APPEAR_OFFLINE:
			state["offline"] = f["enabled"]
			return [[Opcodes.SMSG_APPEAR_OFFLINE, {"enabled": f["enabled"]}], _result(Opcodes.SocialCommand.SOCIAL_CMD_APPEAR_OFFLINE)]
		Opcodes.CMSG_SET_CHRONICLE_OPT_IN:
			state["chronicle"] = f["enabled"]
			return [[Opcodes.SMSG_CHRONICLE_OPT_IN, {"enabled": f["enabled"]}]]
		Opcodes.CMSG_JOIN_CHANNEL, Opcodes.CMSG_LEAVE_CHANNEL:
			var joins := opcode == Opcodes.CMSG_JOIN_CHANNEL
			return [[Opcodes.SMSG_CHANNEL_NOTIFY, {"notify": Opcodes.ChatChannelNotify.CHANNEL_JOINED if joins else Opcodes.ChatChannelNotify.CHANNEL_LEFT,
				"channel_id": f["channel_id"], "zone_id": 0}]]
		Opcodes.CMSG_SET_WATCHED_FACTION:
			state["watched"] = f["faction_id"]
			return []
	return _guild_order(opcode, f, c, state)


func _guild_order(opcode: int, f: Dictionary, c: Dictionary, state: Dictionary) -> Array:
	var guild: Dictionary = state["guild"]
	match opcode:
		Opcodes.CMSG_GUILD_CREATE:
			state["guild"] = _new_guild(f["name"], c)
			return [_result(Opcodes.SocialCommand.SOCIAL_CMD_GUILD_CREATE, 0, f["name"]), [Opcodes.SMSG_GUILD_ROSTER, state["guild"]]]
		Opcodes.CMSG_GUILD_ACCEPT:
			state["guild"] = _new_guild("La Campana Rota", c)
			state["guild"]["members"][0]["rank_id"] = 4
			state["guild"]["members"][1]["rank_id"] = 0
			return [_result(Opcodes.SocialCommand.SOCIAL_CMD_GUILD_ACCEPT), [Opcodes.SMSG_GUILD_ROSTER, state["guild"]]]
	if guild.is_empty():
		return [_result(Opcodes.SocialCommand.SOCIAL_CMD_GUILD_ROSTER, Opcodes.SocialResult.SOCIAL_NOT_IN_GUILD)] if opcode == Opcodes.CMSG_GUILD_ROSTER else []
	var target := {}
	for m in guild["members"]:
		if m["guid"] == f.get("guid", 0):
			target = m
	match opcode:
		Opcodes.CMSG_GUILD_ROSTER:
			return [[Opcodes.SMSG_GUILD_ROSTER, guild]]
		Opcodes.CMSG_GUILD_INVITE:
			if f["name"] == SAYS_NO:
				return [_result(Opcodes.SocialCommand.SOCIAL_CMD_GUILD_INVITE, 0, f["name"]), _result(Opcodes.SocialCommand.SOCIAL_CMD_GUILD_DECLINE, 0, f["name"])]
			guild["members"].append(_member(6000 + guild["members"].size(), f["name"], 4, 8, 3, 1))
			return [_result(Opcodes.SocialCommand.SOCIAL_CMD_GUILD_INVITE, 0, f["name"]), _event(Opcodes.GuildEvent.GUILD_EVENT_JOINED, f["name"], "", 4)]
		Opcodes.CMSG_GUILD_LEAVE:
			state["guild"] = {}
			return [_event(Opcodes.GuildEvent.GUILD_EVENT_LEFT, c["name"], c["name"], 0), _result(Opcodes.SocialCommand.SOCIAL_CMD_GUILD_LEAVE)]
		Opcodes.CMSG_GUILD_MOTD:
			guild["motd"] = f["text"]
			return [_event(Opcodes.GuildEvent.GUILD_EVENT_MOTD, c["name"], f["text"], 0)]
		Opcodes.CMSG_GUILD_RANKS:
			match f["action"]:
				Opcodes.GuildRankAction.GUILD_RANK_EDIT:
					guild["ranks"][f["rank_id"]].merge({"name": f["name"], "rights": f["rights"]}, true)
				Opcodes.GuildRankAction.GUILD_RANK_ADD:
					guild["ranks"].append({"rank_id": guild["ranks"].size(), "name": f["name"], "rights": f["rights"]})
				_:
					guild["ranks"].pop_back()
			return [_event(Opcodes.GuildEvent.GUILD_EVENT_RANKS, c["name"], "", 0), [Opcodes.SMSG_GUILD_ROSTER, guild]]
	if target.is_empty():
		return []
	match opcode:
		Opcodes.CMSG_GUILD_REMOVE:
			guild["members"].erase(target)
			return [_event(Opcodes.GuildEvent.GUILD_EVENT_REMOVED, c["name"], target["name"], target["rank_id"])]
		Opcodes.CMSG_GUILD_PROMOTE, Opcodes.CMSG_GUILD_DEMOTE:
			var up := opcode == Opcodes.CMSG_GUILD_PROMOTE
			target["rank_id"] += -1 if up else 1
			return [_event(Opcodes.GuildEvent.GUILD_EVENT_PROMOTED if up else Opcodes.GuildEvent.GUILD_EVENT_DEMOTED, c["name"], target["name"], target["rank_id"])]
		Opcodes.CMSG_GUILD_SET_LEADER:
			for m in guild["members"]:
				if m["guid"] == c["guid"]:
					m["rank_id"] = 1
			target["rank_id"] = 0
			return [_event(Opcodes.GuildEvent.GUILD_EVENT_LEADER, c["name"], target["name"], 0)]
	return []


func _state(c: Dictionary) -> Dictionary:
	if not c.has("fame"):
		c["fame"] = {"guild": {}, "titles": [1, 2, 202], "title": 0, "in_chat": 0, "privacy": {"hide_public": 1, "hide_ingame": 0},
			"offline": 0, "chronicle": 0, "watched": 0}
	return c["fame"]


static func _new_guild(guild_name: String, c: Dictionary) -> Dictionary:
	var ranks := []
	for i in GUILD_RANKS.size():
		ranks.append({"rank_id": i, "name": GUILD_RANKS[i][0], "rights": GUILD_RANKS[i][1]})
	return {"guild_id": 7, "name": guild_name, "motd": "Esta noche, a la Brecha de las Campanas.", "ranks": ranks,
		"members": [_member(c["guid"], c["name"], 0, c["level"], c["class_id"], 1), _member(5001, "Leonor", 1, 14, 2, 1),
			_member(5002, "Tello", 3, 9, 4, 0, 12), _member(5004, "Aldonza", 2, 22, 5, 1)]}


static func _member(guid: int, member_name: String, rank_id: int, level: int, class_id: int, online: int, days: int = 0) -> Dictionary:
	return {"guid": guid, "name": member_name, "rank_id": rank_id, "level": level, "class_id": class_id, "online": online,
		"zone_id": online, "days_offline": days}


static func _event(event: int, who: String, target: String, rank_id: int) -> Array:
	return [Opcodes.SMSG_GUILD_EVENT, {"event": event, "name": who, "target_name": target, "rank_id": rank_id}]


static func _result(command: int, result: int = 0, who: String = "") -> Array:
	return [Opcodes.SMSG_SOCIAL_RESULT, {"command": command, "result": result, "name": who}]


## Two pages: one full and one with what is left.
func _board(c: Dictionary, f: Dictionary) -> Dictionary:
	var rows := []
	for i in FameController.PAGE_SIZE if f["page"] == 0 else 3:
		var place: int = f["page"] * FameController.PAGE_SIZE + i + 1
		rows.append({"rank": place, "name": "Jugador %s" % String.chr(65 + i), "faction_side": f["faction_side"] if f["faction_side"] != 0 else 1 + place % 2,
			"race_id": 1, "class_id": 1 + place % 10, "value": 5000 - place * 13})
	return {"result": Opcodes.LeaderboardResult.LEADERBOARD_OK, "board": f["board"], "faction_side": f["faction_side"], "page": f["page"],
		"season_id": 1, "computed_at": 1797325200, "own_rank": 41, "own_value": 120, "rows": rows}
