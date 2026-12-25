extends RefCounted
## The part of the simulated server (--mock) with the messages of the complete
## game: places, quest areas, talents, group, friends, trade, mail,
## professions, achievements and dungeons, and a boss to look at. Follows the
## contracts of shared/protocol; like the rest of the mock, it is no second
## implementation of the rules. Never exported.

const ZONE_ID := 901  # not in the data: its name and levels come in the message
const COMPANION := "Bruma"
const DUNGEON_ID := 1
const DUNGEON_ENTRANCE := Vector2(60.5, 60.5)
const DUNGEON_MAP := 2
const BOSS_CHAT := "jefe"  # saying this starts the fight to look at
const ROLL_CHAT := "tirada"  # and this, two rolls with the companion
const ROLLS := {9001: 102, 9002: 104}  # roll_id -> item
const QUEST_ID := 501
const QUEST_AREA := Vector2(90.5, 32.5)
const MAIL := [{"mail_id": 1, "type": 0, "sender_guid": 0, "subject": "mail.breach_reward", "body": "", "money": 1250, "expires_in_s": 2592000, "read": 0},
	{"mail_id": 2, "type": 0, "sender_guid": 0, "subject": "mail.loot_overflow", "body": "", "money": 0, "expires_in_s": 864000, "read": 0}]
const ATTACHMENTS := [{"mail_id": 2, "attachment_id": 7, "item_entry": 103, "count": 5}]


## What the server says when entering the world, after the character.
func login(c: Dictionary) -> Array:
	var state := _state(c)
	return [[Opcodes.SMSG_ZONE_CHANGED, _zone()],
		[Opcodes.SMSG_MAP_PLACES, {"more": 0, "places": [_place(1, PlacesState.Kind.TOWN, "Puerto Viejo", 40.5, 20.5),
			_place(2, PlacesState.Kind.GRAVEYARD, "Cementerio de San Roque", 12.5, 44.5),
			_place(3, PlacesState.Kind.DUNGEON, "Cripta de la Marea", DUNGEON_ENTRANCE.x, DUNGEON_ENTRANCE.y)]}],
		[Opcodes.SMSG_TALENTS, _talents(c, Opcodes.TalentResult.TALENT_INFO)],
		[Opcodes.SMSG_PROFESSIONS, _professions(state)],
		[Opcodes.SMSG_FRIEND_LIST, {"friends": state["friends"], "ignores": state["ignores"]}],
		[Opcodes.SMSG_ALL_ACHIEVEMENTS, {"character_guid": c["guid"], "total_points": 10, "final": 1, "achievements": [{"achievement_id": _first_achievement(), "earned_at": 1797000000}]}],
	] + quest_areas(c)


func quest_areas(c: Dictionary) -> Array:
	if c.get("quest", {}).is_empty():
		return []
	return [[Opcodes.SMSG_QUEST_AREAS, {"quest_id": QUEST_ID, "areas": [
		{"objective": 0, "map_id": 1, "x": QUEST_AREA.x, "y": QUEST_AREA.y, "radius": 10.0},
		{"objective": QuestController.TURN_IN, "map_id": 1, "x": 32.5, "y": 32.5, "radius": 0.0}]}]]


## The offer of the dungeon, when walking up to its entrance.
func tick(c: Dictionary) -> Array:
	var state := _state(c)
	var near: bool = c["map_id"] != DUNGEON_MAP and Vector2(c["x"], c["y"]).distance_to(DUNGEON_ENTRANCE) <= 3.0
	if near == state["at_entrance"]:
		return []
	state["at_entrance"] = near
	return [[Opcodes.SMSG_DUNGEON_OFFER, offer(state) if near else {"dungeon_id": 0, "name": "", "description": "", "min_level": 0, "max_level": 0,
		"players_inside": 0, "bosses_killed": 0, "bosses_total": 0}]]


func offer(state: Dictionary) -> Dictionary:
	return {"dungeon_id": DUNGEON_ID, "name": "Cripta de la Marea", "description": "Bajo la abadía hay una cripta que el mar llena cada noche. Alguien sigue tocando la campana.",
		"min_level": 8, "max_level": 12, "players_inside": 0, "bosses_killed": state["bosses_killed"], "bosses_total": 2}


func handle(server: RefCounted, opcode: int, f: Dictionary, conn: Dictionary) -> Array:
	if not conn.has("character"):
		return []
	var c: Dictionary = conn["character"]
	var state := _state(c)
	match opcode:
		Opcodes.CMSG_LEARN_TALENT:
			return _learn_talent(c, state, f)
		Opcodes.CMSG_ADD_FRIEND:
			return _add_friend(state, f["name"])
		Opcodes.CMSG_DEL_FRIEND:
			var gone: Array = state["friends"].filter(func(e: Dictionary) -> bool: return e["guid"] == f["guid"])
			state["friends"] = state["friends"].filter(func(e: Dictionary) -> bool: return e["guid"] != f["guid"])
			return [] if gone.is_empty() else [[Opcodes.SMSG_FRIEND_STATUS, _friend_status(gone[0], Opcodes.FriendStatus.FRIEND_REMOVED)]]
		Opcodes.CMSG_ADD_IGNORE:
			state["ignores"].append({"guid": 7000 + state["ignores"].size(), "name": f["name"]})
			return [_social(Opcodes.SocialCommand.SOCIAL_CMD_ADD_IGNORE, Opcodes.SocialResult.SOCIAL_OK, f["name"]),
				[Opcodes.SMSG_FRIEND_LIST, {"friends": state["friends"], "ignores": state["ignores"]}]]
		Opcodes.CMSG_DEL_IGNORE:
			state["ignores"] = state["ignores"].filter(func(e: Dictionary) -> bool: return e["guid"] != f["guid"])
			return [[Opcodes.SMSG_FRIEND_LIST, {"friends": state["friends"], "ignores": state["ignores"]}]]
		Opcodes.CMSG_GROUP_INVITE:
			if f["name"] != COMPANION:
				return [_social(Opcodes.SocialCommand.SOCIAL_CMD_GROUP_INVITE, Opcodes.SocialResult.SOCIAL_NOT_FOUND, f["name"])]
			state["leader"] = c["guid"]  # accepts at once
			return [_social(Opcodes.SocialCommand.SOCIAL_CMD_GROUP_INVITE, Opcodes.SocialResult.SOCIAL_OK, COMPANION), _group(server, c, state)]
		Opcodes.CMSG_GROUP_ACCEPT:
			state["leader"] = _companion(server)["guid"]
			return [_group(server, c, state)]
		Opcodes.CMSG_GROUP_LEAVE, Opcodes.CMSG_GROUP_UNINVITE:
			state["leader"] = 0
			return [_group(server, c, state)]
		Opcodes.CMSG_GROUP_SET_LEADER:
			state["leader"] = f["guid"]
			return [_group(server, c, state)]
		Opcodes.CMSG_GROUP_SET_LOOT:
			state["loot_method"] = f["method"]
			state["loot_threshold"] = f["threshold"]
			state["master"] = f["master_guid"]
			return [_group(server, c, state)]
		Opcodes.CMSG_LOOT_ROLL when ROLLS.has(f["roll_id"]):
			return _roll(server, c, f)
		Opcodes.CMSG_INITIATE_TRADE, Opcodes.CMSG_SET_TRADE_ITEM, Opcodes.CMSG_CLEAR_TRADE_ITEM, Opcodes.CMSG_SET_TRADE_MONEY, \
		Opcodes.CMSG_ACCEPT_TRADE, Opcodes.CMSG_UNACCEPT_TRADE, Opcodes.CMSG_CANCEL_TRADE:
			return _trade(opcode, f, state)
		Opcodes.CMSG_GET_MAIL_LIST:
			return [[Opcodes.SMSG_MAIL_LIST, {"mails": state["mails"], "attachments": state["attachments"]}]]
		Opcodes.CMSG_MAIL_TAKE_ITEM, Opcodes.CMSG_MAIL_TAKE_MONEY, Opcodes.CMSG_MAIL_DELETE:
			return _mail(opcode, f, state)
		Opcodes.CMSG_LEARN_PROFESSION:
			state["professions"][f["profession_id"]] = {"profession_id": f["profession_id"], "skill": 1, "max_skill": 75, "rank": 1}
			return [[Opcodes.SMSG_SKILL_UPDATE, state["professions"][f["profession_id"]]],
				[Opcodes.SMSG_LEARN_PROFESSION_RESULT, {"result": Opcodes.ProfessionResult.PROF_OK, "profession_id": f["profession_id"], "rank": 1, "recipes": []}]]
		Opcodes.CMSG_UNLEARN_PROFESSION:
			state["professions"].erase(f["profession_id"])
			return [[Opcodes.SMSG_SKILL_UPDATE, {"profession_id": f["profession_id"], "skill": 0, "max_skill": 0, "rank": 0}]]
		Opcodes.CMSG_CRAFT:
			var recipe := ProfessionController.recipe(f["recipe_id"])
			var mine: Dictionary = state["professions"][int(recipe["profession_id"])]
			mine["skill"] += 1
			return [[Opcodes.SMSG_CRAFT_START, {"recipe_id": f["recipe_id"], "cast_ms": int(recipe["cast_ms"]), "remaining": 0}],
				[Opcodes.SMSG_CRAFT_RESULT, {"result": Opcodes.CraftResult.CRAFT_OK, "recipe_id": f["recipe_id"], "item_id": int(recipe["result_item"]), "count": 1, "skill_after": mine["skill"]}],
				[Opcodes.SMSG_SKILL_UPDATE, mine]]
		Opcodes.CMSG_DUNGEON_ENTER:
			c["dungeon_back"] = [c["map_id"], c["x"], c["y"]]
			return _move(server, c, DUNGEON_MAP, 32.5, 32.5, conn) + [[Opcodes.SMSG_DUNGEON_STATE, _dungeon_state(state)]]
		Opcodes.CMSG_DUNGEON_LEAVE:
			var back: Array = c.get("dungeon_back", [1, 32.5, 32.5])
			return _move(server, c, back[0], back[1], back[2], conn) + [[Opcodes.SMSG_DUNGEON_STATE, {"dungeon_id": 0, "name": "", "group_size": 0, "bosses": []}]]
		Opcodes.CMSG_DUNGEON_RESET:
			state["bosses_killed"] = 0
			return [[Opcodes.SMSG_DUNGEON_RESULT, {"dungeon_id": f["dungeon_id"], "result": Opcodes.DungeonResult.DUNGEON_OK}],
				[Opcodes.SMSG_DUNGEON_OFFER, offer(state)]]
	return []


## A fight to look at: the wolf plays the boss, with one area of each kind.
func boss_fight(server: RefCounted, c: Dictionary) -> Array:
	var boss: Dictionary = server.npcs.back()
	var at := Vector2(c["x"], c["y"])
	var line: Dictionary = server._message(Opcodes.ChatMsgType.CHAT_MSG_YELL, 0, boss["guid"], boss["name"], "¡La marea se lo lleva todo!")
	return [[Opcodes.SMSG_ENCOUNTER, {"boss_guid": boss["guid"], "template_id": boss["template_id"], "state": Opcodes.EncounterState.ENCOUNTER_START, "phase": 1, "elapsed_ms": 0}],
		[Opcodes.SMSG_MESSAGECHAT, line],
		_ground(1, Opcodes.GroundShape.GROUND_CIRCLE, Opcodes.GroundStyle.GROUND_DANGER, at + Vector2(-5, 0), 2.5, 0.0, 0.0),
		_ground(2, Opcodes.GroundShape.GROUND_CIRCLE, Opcodes.GroundStyle.GROUND_SAFE, at + Vector2(5, 0), 2.0, 0.0, 0.0),
		_ground(3, Opcodes.GroundShape.GROUND_CONE, Opcodes.GroundStyle.GROUND_FIRE, at + Vector2(0, -3), 5.0, 1.0, -PI / 2.0),
		_ground(4, Opcodes.GroundShape.GROUND_LINE, Opcodes.GroundStyle.GROUND_WATER, at + Vector2(-6, 5), 12.0, 1.5, 0.0),
		_ground(5, Opcodes.GroundShape.GROUND_RING, Opcodes.GroundStyle.GROUND_SHADOW, at, 9.0, 7.0, 0.0)]


## Two rolls to look at, and to answer.
func rolls_to_answer() -> Array:
	return ROLLS.keys().map(func(id: int) -> Array:
		return [Opcodes.SMSG_LOOT_START_ROLL, {"roll_id": id, "loot_id": 1, "loot_slot": id - 9001, "entry": ROLLS[id], "count": 1, "timeout_ms": 60000, "can_need": 1}])


## The companion always chooses greed; its number is 50 and ours, 75.
static func _roll(server: RefCounted, c: Dictionary, f: Dictionary) -> Array:
	var greed := Opcodes.LootRollChoice.LOOT_ROLL_GREED
	var other: int = _companion(server)["guid"]
	var we_win: bool = f["choice"] != Opcodes.LootRollChoice.LOOT_ROLL_PASS
	var winner := {"roll_id": f["roll_id"], "winner_guid": c["guid"] if we_win else other, "choice": f["choice"] if we_win else greed,
		"number": 75 if we_win else 50, "by_mail": 0}
	return [[Opcodes.SMSG_LOOT_ROLL, {"roll_id": f["roll_id"], "player_guid": c["guid"], "choice": f["choice"], "number": 0}],
		[Opcodes.SMSG_LOOT_ROLL, {"roll_id": f["roll_id"], "player_guid": other, "choice": greed, "number": 0}],
		[Opcodes.SMSG_LOOT_ROLL, {"roll_id": f["roll_id"], "player_guid": winner["winner_guid"], "choice": winner["choice"], "number": winner["number"]}],
		[Opcodes.SMSG_LOOT_ROLL_WON, winner]]


static func _ground(id: int, shape: int, style: int, at: Vector2, size_a: float, size_b: float, angle: float) -> Array:
	return [Opcodes.SMSG_GROUND_ZONE, {"zone_id": id, "caster_guid": 0, "spell_id": 0, "shape": shape, "style": style, "x": at.x, "y": at.y,
		"size_a": size_a, "size_b": size_b, "angle": angle, "warn_ms": 4000, "active_ms": 3000, "tiles": []}]


func _state(c: Dictionary) -> Dictionary:
	if not c.has("extra"):
		c["extra"] = {"friends": [{"guid": 5001, "name": "Leonor", "mutual": 1, "online": 1, "level": 14, "class_id": 2, "zone_id": 1, "note": ""},
				{"guid": 5002, "name": "Tello", "mutual": 0, "online": 0, "level": 0, "class_id": 0, "zone_id": 0, "note": ""}],
			"ignores": [], "talents": {}, "leader": 0, "loot_method": Opcodes.LootMethod.LOOT_NEED_GREED, "loot_threshold": 2, "master": 0, "trade": {},
			"mails": MAIL.duplicate(true), "attachments": ATTACHMENTS.duplicate(true), "bosses_killed": 0, "at_entrance": false,
			"professions": {1: {"profession_id": 1, "skill": 30, "max_skill": 75, "rank": 1}}}
	return c["extra"]


static func _zone() -> Dictionary:
	return {"zone_id": ZONE_ID, "name": "Campos de Prueba", "min_level": 8, "max_level": 14, "owner": GameData.FACTION_SEAL, "sanctuary": 0, "rest_area": 1, "pvp": 1}


static func _place(id: int, kind: int, place_name: String, x: float, y: float) -> Dictionary:
	return {"poi_id": id, "kind": kind, "zone_id": ZONE_ID, "name": place_name, "x": x, "y": y}


static func _first_achievement() -> int:
	return int(AchievementController.data()["achievements"][0]["id"])


func _talents(c: Dictionary, result: int) -> Dictionary:
	var rows := TalentsWindow.rows_of(c["class_id"])
	var chosen: Dictionary = _state(c)["talents"]
	return {"result": result, "unlocked_rows": mini(int(c["level"]) / 10, rows.size()), "next_change_ms": 0,
		"choices": chosen.keys().map(func(row: int) -> Dictionary: return {"row": row, "column": chosen[row], "spell_id": int(rows[row][chosen[row]])})}


func _learn_talent(c: Dictionary, state: Dictionary, f: Dictionary) -> Array:
	var rows := TalentsWindow.rows_of(c["class_id"])
	if f["row"] >= int(c["level"]) / 10 or f["row"] >= rows.size():
		return [[Opcodes.SMSG_TALENTS, _talents(c, Opcodes.TalentResult.TALENT_ROW_LOCKED)]]
	state["talents"][f["row"]] = f["column"]
	return [[Opcodes.SMSG_TALENTS, _talents(c, Opcodes.TalentResult.TALENT_OK)]]


func _professions(state: Dictionary) -> Dictionary:
	return {"vigor": 80, "max_vigor": 100, "professions": state["professions"].values(),
		"recipes": ProfessionController.recipes_of(1).filter(func(r: Dictionary) -> bool: return r["learned_from"] == "START").map(func(r: Dictionary) -> Dictionary: return {"recipe_id": int(r["recipe_id"])})}


func _add_friend(state: Dictionary, friend_name: String) -> Array:
	if friend_name != COMPANION:
		return [_social(Opcodes.SocialCommand.SOCIAL_CMD_ADD_FRIEND, Opcodes.SocialResult.SOCIAL_NOT_FOUND, friend_name)]
	var friend := {"guid": 5003, "name": friend_name, "mutual": 0, "online": 0, "level": 0, "class_id": 0, "zone_id": 0, "note": ""}
	state["friends"].append(friend)
	return [_social(Opcodes.SocialCommand.SOCIAL_CMD_ADD_FRIEND, Opcodes.SocialResult.SOCIAL_OK, friend_name),
		[Opcodes.SMSG_FRIEND_STATUS, _friend_status(friend, Opcodes.FriendStatus.FRIEND_ADDED)]]


static func _friend_status(friend: Dictionary, status: int) -> Dictionary:
	var f := friend.duplicate()
	f.erase("note")
	f["status"] = status
	return f


static func _social(command: int, result: int, who: String) -> Array:
	return [Opcodes.SMSG_SOCIAL_RESULT, {"command": command, "result": result, "name": who}]


static func _companion(server: RefCounted) -> Dictionary:
	return server.npcs.filter(func(n: Dictionary) -> bool: return n["name"] == COMPANION)[0]


static func _group(server: RefCounted, c: Dictionary, state: Dictionary) -> Array:
	if state["leader"] == 0:
		return [Opcodes.SMSG_GROUP_LIST, {"group_id": 0, "leader_guid": 0, "loot_method": 0, "loot_threshold": 0, "master_guid": 0, "members": []}]
	var members := []
	for m: Dictionary in [c, _companion(server)]:
		members.append({"guid": m["guid"], "name": m["name"], "online": 1, "level": m["level"], "class_id": m["class_id"]})
	return [Opcodes.SMSG_GROUP_LIST, {"group_id": 1, "leader_guid": state["leader"], "loot_method": state["loot_method"], "loot_threshold": state["loot_threshold"],
		"master_guid": state["master"], "members": members}]


## The other one accepts anything as soon as we do.
static func _trade(opcode: int, f: Dictionary, state: Dictionary) -> Array:
	var t: Dictionary = state["trade"]
	var status := func(code: int, reason: int) -> Array:
		return [Opcodes.SMSG_TRADE_STATUS, {"trade_id": t.get("trade_id", 1), "status": code, "reason": reason, "other_guid": t.get("other", 0)}]
	if opcode == Opcodes.CMSG_INITIATE_TRADE:
		t.merge({"trade_id": 1, "other": f["target_guid"], "revision": 1, "items": {}, "money": 0}, true)
		return [status.call(Opcodes.TradeStatus.TRADE_PROPOSED, 0), status.call(Opcodes.TradeStatus.TRADE_OPEN, 0), _trade_update(t, 0)]
	if t.is_empty():
		return []
	match opcode:
		Opcodes.CMSG_CANCEL_TRADE:
			var bye: Array = status.call(Opcodes.TradeStatus.TRADE_CANCELLED, Opcodes.TradeReason.TRADE_REASON_CANCELLED)
			t.clear()
			return [bye]
		Opcodes.CMSG_ACCEPT_TRADE:
			if f["revision"] != t["revision"]:
				return [status.call(Opcodes.TradeStatus.TRADE_OPEN, Opcodes.TradeReason.TRADE_REASON_ACCEPT_LOCKED)]
			var done: Array = status.call(Opcodes.TradeStatus.TRADE_COMPLETE, 0)
			t.clear()
			return [done]
		Opcodes.CMSG_SET_TRADE_ITEM:
			t["items"][f["trade_slot"]] = {"trade_slot": f["trade_slot"], "item_entry": f["item_entry"], "count": f["count"]}
		Opcodes.CMSG_CLEAR_TRADE_ITEM:
			t["items"].erase(f["trade_slot"])
		Opcodes.CMSG_SET_TRADE_MONEY:
			t["money"] = f["amount"]
	t["revision"] += 1
	return [_trade_update(t, 2000)]


static func _trade_update(t: Dictionary, unlock_ms: int) -> Array:
	return [Opcodes.SMSG_TRADE_UPDATE, {"trade_id": t["trade_id"], "revision": t["revision"], "accept_unlock_in_ms": unlock_ms, "my_money": t["money"],
		"my_accepted": 0, "my_items": t["items"].values(), "their_money": 300, "their_accepted": 0, "their_items": [{"trade_slot": 0, "item_entry": 105, "count": 1}]}]


static func _mail(opcode: int, f: Dictionary, state: Dictionary) -> Array:
	var mail: Array = state["mails"].filter(func(m: Dictionary) -> bool: return m["mail_id"] == f["mail_id"])
	var result := Opcodes.MailResult.MAIL_OK
	var action := Opcodes.MailAction.MAIL_ACTION_DELETE
	if mail.is_empty():
		result = Opcodes.MailResult.MAIL_NOT_FOUND
	elif opcode == Opcodes.CMSG_MAIL_TAKE_ITEM:
		action = Opcodes.MailAction.MAIL_ACTION_TAKE_ITEM
		state["attachments"] = state["attachments"].filter(func(a: Dictionary) -> bool: return a["attachment_id"] != f["attachment_id"])
	elif opcode == Opcodes.CMSG_MAIL_TAKE_MONEY:
		action = Opcodes.MailAction.MAIL_ACTION_TAKE_MONEY
		mail[0]["money"] = 0
	else:
		state["mails"].erase(mail[0])
	return [[Opcodes.SMSG_MAIL_RESULT, {"request_id": f["request_id"], "action": action, "result": result, "mail_id": f["mail_id"]}]]


static func _dungeon_state(state: Dictionary) -> Dictionary:
	return {"dungeon_id": DUNGEON_ID, "name": "Cripta de la Marea", "group_size": 3, "bosses": [
		{"template_id": 2, "name": "El Campanero", "killed": int(state["bosses_killed"] > 0)}, {"template_id": 1, "name": "La Ahogada", "killed": 0}]}


static func _move(server: RefCounted, c: Dictionary, map_id: int, x: float, y: float, conn: Dictionary) -> Array:
	c["map_id"] = map_id
	c["x"] = x
	c["y"] = y
	conn["inputs"].clear()
	conn["chunk"] = Vector2i(-99999, -99999)  # announces the land again
	return [[Opcodes.SMSG_TELEPORT, {"map_id": map_id, "x": x, "y": y, "facing": 0, "cause": Opcodes.TeleportCause.TELEPORT_SERVER}]] + server._world_updates(conn)
