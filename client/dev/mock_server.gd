extends RefCounted
## Simulated server for development and tests (--mock). Never exported:
## export_presets.cfg excludes res://dev/. It plays the authserver and the
## worldserver following docs/sistemas/01-cuentas-y-acceso.md and
## 02-personajes.md, so the screens can be built before the real server.
##
## It is NOT a second implementation of the game: the real decisions live in
## server/. Keep it simple; when the real server is ready, run the client
## against it and delete what is no longer needed.
##
## One instance is shared by every simulated connection (auth and world), like
## one database behind both servers. Each connection has its own state
## dictionary ("conn"): account, session state, character in the world.

const NameRules := preload("res://dev/name_rules.gd")
const MockWorld := preload("res://dev/mock_world.gd")
const MockExtra := preload("res://dev/mock_extra.gd")
const MockFame := preload("res://dev/mock_fame.gd")

const MAX_FAILED_LOGONS := 5
const RATE_LIMIT_SECONDS := 300
# Same defaults as the real authserver (authserver.d/s01_accounts.conf.dist).
const MINIMUM_AGE := 14
const PRIVACY_VERSION := "1"
const RULES_VERSION := "1"
const MAX_CHARACTERS := 10
const DELETE_KEEP_LEVEL := 5  # level 5+ goes to "deleted" for 30 days (R19)
const RESTORE_DAYS := 30
const WORLD_PORT := 7401
const START_POSITIONS := {  # race_id -> [map_id, x, y, facing]; provisional (17-mundo-zonas-y-viaje.md)
	1: [1, 32.5, 32.5, 0], 2: [1, 32.5, 32.5, 0], 3: [1, 32.5, 32.5, 0], 4: [1, 32.5, 32.5, 0],
	5: [2, 32.5, 32.5, 0], 6: [2, 32.5, 32.5, 0], 7: [2, 32.5, 32.5, 0], 8: [2, 32.5, 32.5, 0],
}

## Test accounts: account -> password. "suspendida" and "bloqueada" exist to
## show those screens. Fake, local-only values.
var accounts := {"prueba": "prueba", "suspendida": "prueba", "bloqueada": "prueba", "nueva": "prueba"}
var failed_logons := 0
var realms := [
	{"id": 1, "name": "Brumaria", "status": Opcodes.RealmStatus.REALM_RECOMMENDED, "region": "España y Latinoamérica",
		"population": Opcodes.RealmPopulation.POPULATION_MEDIUM},
	{"id": 2, "name": "Velo Gris (pruebas)", "status": Opcodes.RealmStatus.REALM_OFFLINE, "region": "Pruebas",
		"population": Opcodes.RealmPopulation.POPULATION_LOW},
]
## account -> Array of character Dictionaries (the SMSG_CHAR_ENUM fields + extra state).
var characters := {}
var last_guid := {}  # account -> guid
var next_guid := 1
var tickets := {}  # ticket hex -> {account, realm_id}
## Extra responders for tests: opcode -> func(fields, conn) -> Array of [opcode, fields].
var overrides := {}
var extra := MockExtra.new()  # the messages of the complete game
var fame := MockFame.new()  # guild, titles, privacy, channels
var world := MockWorld.new(1347, [Vector2(32.5, 32.5)])
const PLAYER_SPEED := 4.0  # tiles per second
const VIEW_CHUNKS := 1  # chunks around the player's chunk that the client gets
const VIEW_RADIUS := 40.0  # tiles: entities closer than this are visible
## Wandering creatures and a fake player, so the world is not empty.
var npcs: Array[Dictionary] = []
## Whether the land around is contested: elsewhere players do not fight (17).
var contested := true
var next_npc_guid := 1000000
var next_message_id := 1
## The battle cycle of the mock: three Breaches on the front.
var battle := {}
## The time of this server, in Unix seconds. The tests put a fixed one: the choice
## of a Breach closes before each bell, and they have to pass at any time.
var clock := func() -> int: return int(Time.get_unix_time_from_system())
## class_id -> power_type of the server (03): 1 mana, 2 rage, 3 energy, 4 focus.
const CLASS_POWER := {1: 2, 2: 1, 3: 4, 4: 3, 5: 1, 6: 1, 7: 1, 8: 1, 9: 1, 10: 3}
const POWER_MANA := 1
const POWER_RAGE := 2
## Combat (05): swing every 2 s, melee reach 1.6 tiles.
const SWING_TICKS := 40
const CREATURE_SWING_TICKS := 50
const MELEE_RANGE := 1.6
const RESPAWN_TICKS := 300
const XP_PER_LEVEL := 400
const EXPLORATION_XP := 60
const BATTLE_MIN_LEVEL := 10
const PVP_MIN_LEVEL := 10
## What the trainer teaches to warriors (06), as in trainers.json: spell_id -> copper.
const TRAINER_SPELLS := {1002: 90, 1003: 250, 1004: 490, 1005: 810, 1006: 1210, 1007: 1690, 1008: 3610}
const FILTER := ["mierda", "puta", "joder"]


func _init() -> void:
	# "prueba" starts with two characters so the selection screen has something to show.
	_add_character("prueba", "Peña", 1, 1, 12)["to_learn"] = [1006]  # something to ask the trainer for
	_add_character("prueba", "Gorza", 5, 6, 3)


## Handles one packet from a connection and returns the replies as
## an Array of [opcode, fields: Dictionary].
func handle(opcode: int, fields: Dictionary, conn: Dictionary) -> Array:
	if overrides.has(opcode):
		return overrides[opcode].call(fields, conn)
	match opcode:
		Opcodes.CMSG_PING:
			return [[Opcodes.SMSG_PONG, {"sequence": fields["sequence"]}]]
		Opcodes.CMSG_AUTH_SESSION:
			return [[Opcodes.SMSG_AUTH_RESPONSE, _auth_session(fields, conn)]]
		Opcodes.CMSG_CHAR_ENUM:
			return [[Opcodes.SMSG_CHAR_ENUM, _char_enum(conn)]]
		Opcodes.CMSG_CHAR_NAME_CHECK:
			return [[Opcodes.SMSG_CHAR_NAME_CHECK, {"result": _name_result(fields["name"])}]]
		Opcodes.CMSG_CHAR_CREATE:
			return [[Opcodes.SMSG_CHAR_CREATE, _char_create(fields, conn)]]
		Opcodes.CMSG_CHAR_DELETE:
			return [[Opcodes.SMSG_CHAR_DELETE, _char_delete(fields, conn)]]
		Opcodes.CMSG_PLAYER_LOGIN:
			return _player_login(fields, conn)
		Opcodes.CMSG_CHUNK_REQUEST:
			return _chunk_request(fields, conn)
		Opcodes.CMSG_ITEM_QUERY:
			return [[Opcodes.SMSG_ITEM_QUERY_RESPONSE, _item_template(fields["entry"])]]
		Opcodes.CMSG_SWAP_ITEM, Opcodes.CMSG_EQUIP_ITEM, Opcodes.CMSG_AUTOSTORE_ITEM, Opcodes.CMSG_SPLIT_ITEM, Opcodes.CMSG_DESTROY_ITEM:
			return _inventory_request(opcode, fields, conn)
		Opcodes.CMSG_REQUEST_STATS:
			if not conn.has("character"):
				return []
			return [[Opcodes.SMSG_UNIT_STATS, _stats(conn["character"])]] + _unit_status(conn["character"])
		Opcodes.CMSG_CREATURE_QUERY:
			return [[Opcodes.SMSG_CREATURE_QUERY_RESPONSE, _creature_template(fields["entry"])]]
		Opcodes.CMSG_LOOT:
			return _loot_open(fields, conn)
		Opcodes.CMSG_AUTOSTORE_LOOT_ITEM, Opcodes.CMSG_AUTOLOOT_ALL, Opcodes.CMSG_LOOT_MONEY:
			return _loot_take(opcode, fields, conn)
		Opcodes.CMSG_LOOT_RELEASE:
			return []
		Opcodes.CMSG_CAST_SPELL:
			return _cast(fields, conn)
		Opcodes.CMSG_QUESTGIVER_STATUS_QUERY:
			return [[Opcodes.SMSG_QUESTGIVER_STATUS, {"npc_guid": fields["npc_guid"], "status": _giver_status(fields["npc_guid"], conn)}]]
		Opcodes.CMSG_QUESTGIVER_HELLO:
			return _quest_hello(fields, conn)
		Opcodes.CMSG_QUESTGIVER_QUERY_QUEST:
			return [[Opcodes.SMSG_QUEST_DETAILS, _quest_details(fields["npc_guid"])]]
		Opcodes.CMSG_QUESTGIVER_ACCEPT_QUEST:
			return _quest_accept(fields, conn)
		Opcodes.CMSG_QUESTGIVER_COMPLETE_QUEST:
			return [[Opcodes.SMSG_QUESTGIVER_OFFER_REWARD, {"npc_guid": fields["npc_guid"], "quest_id": QUEST_ID,
				"completion_text": "Que Dios te lo pague. Toma, para el camino.", "reward_xp": 250, "reward_money": 150,
				"reward_items": [{"choice": 1, "item_id": 102, "count": 1}, {"choice": 1, "item_id": 103, "count": 5}], "reward_reputation": []}]]
		Opcodes.CMSG_QUESTGIVER_CHOOSE_REWARD:
			return _quest_reward(fields, conn)
		Opcodes.CMSG_QUESTLOG_REMOVE_QUEST:
			conn["character"].erase("quest")
			return [[Opcodes.SMSG_QUEST_RESULT, {"quest_id": QUEST_ID, "result": Opcodes.QuestResult.QUEST_RESULT_ABANDONED, "slot": 0}],
				[Opcodes.SMSG_QUEST_LOG, _quest_log(conn["character"])]]
		Opcodes.CMSG_GOSSIP_HELLO:
			if _npc(fields["npc_guid"]).get("vendor", false):
				return [[Opcodes.SMSG_LIST_INVENTORY, {"vendor_guid": fields["npc_guid"], "can_repair": 1, "items": [
					{"item_entry": 103, "price": 25, "stock": -1, "batch": 5}, {"item_entry": 105, "price": 80, "stock": 3, "batch": 1}]}],
					[Opcodes.SMSG_BUYBACK_LIST, {"items": []}]]
			if _npc(fields["npc_guid"]).get("trainer", false):
				return [[Opcodes.SMSG_GOSSIP_MENU, {"npc_guid": fields["npc_guid"], "text_key": "gossip.greeting.default",
					"options": [{"index": 0, "action": Opcodes.GossipAction.GOSSIP_ACTION_OPEN_TRAINER, "text_key": "gossip.option.trainer"}]}]]
			return []
		Opcodes.CMSG_TRAINER_LIST:
			return _trainer_list(fields, conn)
		Opcodes.CMSG_TRAINER_BUY_SPELL:
			return _trainer_buy(fields, conn)
		Opcodes.CMSG_BUY_ITEM, Opcodes.CMSG_SELL_ITEM:
			return _vendor(opcode, fields, conn)
		Opcodes.CMSG_REPOP_REQUEST:
			return _repop(conn)
		Opcodes.CMSG_RECLAIM_CORPSE:
			return _reclaim(conn)
		Opcodes.CMSG_SET_SELECTION:
			conn["selection"] = fields["target_guid"]
			return []
		Opcodes.CMSG_ATTACK_START:
			return _attack_start(fields, conn)
		Opcodes.CMSG_ATTACK_STOP:
			return _attack_stop(conn)
		Opcodes.CMSG_MESSAGECHAT when fields["text"] == MockExtra.BOSS_CHAT and conn.has("character"):
			return extra.boss_fight(self, conn["character"])
		Opcodes.CMSG_MESSAGECHAT when fields["text"] == MockExtra.ROLL_CHAT and conn.has("character"):
			return extra.rolls_to_answer()
		Opcodes.CMSG_MESSAGECHAT:
			return _chat(fields, conn)
		Opcodes.CMSG_REPORT_PLAYER:
			return [[Opcodes.SMSG_REPORT_RESULT, {"result": Opcodes.ReportResult.REPORT_RECEIVED}]]
		Opcodes.CMSG_BATTLE_STATE_QUERY:
			return [[Opcodes.SMSG_BATTLE_STATE, _battle_state(conn)]]
		Opcodes.CMSG_BATTLE_CHOOSE:
			return [[Opcodes.SMSG_BATTLE_CHOICE_RESULT, _battle_choose(fields, conn)]]
		Opcodes.CMSG_BATTLE_CANCEL_CHOICE:
			conn["character"]["battle_choice"] = [0, Opcodes.BattleSide.BATTLE_SIDE_ATTACK]
			return [[Opcodes.SMSG_BATTLE_CHOICE_RESULT, {"result": Opcodes.BattleChoiceResult.BATTLE_CHOICE_CANCELLED, "battle_id": 1,
				"brecha_id": 0, "side": Opcodes.BattleSide.BATTLE_SIDE_ATTACK, "druid_mode": Opcodes.BattleDruidMode.BATTLE_MODE_NONE}]]
		Opcodes.CMSG_BATTLE_CHRONICLE:
			return [[Opcodes.SMSG_BATTLE_CHRONICLE, {"battle_id": maxi(1, fields["battle_id"]), "found": 1, "text": "Año de 1353. Al tocar la campana, las huestes del Sello cruzaron la niebla de la Brecha de las Brumas y el Velo no pudo sostenerla."}]]
		Opcodes.CMSG_MOVE_INPUT:
			if conn.get("state", 0) == Opcodes.STATE_IN_WORLD:
				conn["inputs"].append([fields["sequence"], fields["direction"], int(fields.get("flags", 0))])
			return []
		Opcodes.CMSG_LOGOUT_REQUEST:
			conn["guid"] = 0
			conn["state"] = Opcodes.STATE_AUTHENTICATED
			return [[Opcodes.SMSG_LOGOUT_RESPONSE, {"result": Opcodes.LogoutResult.LOGOUT_OK, "instant": 1, "wait_seconds": 0}],
				[Opcodes.SMSG_LOGOUT_COMPLETE, {}]]
	return extra.handle(self, opcode, fields, conn) + fame.handle(opcode, fields, conn)


# --- Authserver over HTTP + JSON (01-cuentas-y-acceso.md) ----------------------
# Same results as the real authserver, by name.

var session_tokens := {}  # token -> account


## GET /v1/terms: minimum age and current versions of the privacy policy and
## the rules, for the registration screen.
func http_terms() -> Dictionary:
	return {"minimum_age": MINIMUM_AGE, "privacy_version": PRIVACY_VERSION, "rules_version": RULES_VERSION}


## [param terms]: {age_confirmed, privacy_version, rules_version}, checked in
## the same order as the real authserver (R4 after username and password).
func http_register(username: String, password: String, client_version: int, terms: Dictionary = {}) -> Dictionary:
	var account := username.to_lower()
	if client_version != Opcodes.PROTOCOL_VERSION:
		return {"result": "REGISTER_VERSION_INVALID"}
	if account.length() < 3 or account.length() > 16 or not account.is_valid_identifier():
		return {"result": "REGISTER_INVALID_USERNAME"}
	if password.length() < 8:
		return {"result": "REGISTER_WEAK_PASSWORD"}
	if terms.get("age_confirmed", false) != true or terms.get("privacy_version", "") != PRIVACY_VERSION \
			or terms.get("rules_version", "") != RULES_VERSION:
		return {"result": "REGISTER_TERMS_REQUIRED"}
	if accounts.has(account):
		return {"result": "REGISTER_USERNAME_TAKEN"}
	accounts[account] = password
	return {"result": "REGISTER_OK"}


func http_logon(username: String, password: String, client_version: int) -> Dictionary:
	var account := username.to_lower()
	if client_version != Opcodes.PROTOCOL_VERSION:
		return {"result": "LOGON_VERSION_INVALID"}
	if failed_logons >= MAX_FAILED_LOGONS:
		return {"result": "LOGON_RATE_LIMITED", "wait_seconds": RATE_LIMIT_SECONDS}
	if accounts.get(account, null) != password:
		failed_logons += 1
		return {"result": "LOGON_INVALID_CREDENTIALS"}
	if account == "suspendida":
		return {"result": "LOGON_SUSPENDED", "suspended_until": clock.call() + 3 * 24 * 3600,
			"reason": "Cuenta de prueba suspendida"}
	if account == "bloqueada":
		return {"result": "LOGON_BANNED"}
	failed_logons = 0
	var token := Crypto.new().generate_random_bytes(24).hex_encode()
	session_tokens[token] = account
	return {"result": "LOGON_OK", "session_token": token, "expires_in": 300}


## {} means 401 (no valid session).
func http_realms(token: String) -> Dictionary:
	if not session_tokens.has(token):
		return {}
	var account: String = session_tokens[token]
	var list := []
	for realm in realms:
		list.append({"id": realm["id"], "name": realm["name"], "region": realm["region"],
			"status": Opcodes.RealmStatus.find_key(realm["status"]), "population": Opcodes.RealmPopulation.find_key(realm["population"]),
			"characters": _active(account).size() if realm["id"] == 1 else 0})
	return {"realms": list}


func http_ticket(token: String, realm_id: int) -> Dictionary:
	if not session_tokens.has(token):
		return {}
	var realm: Variant = null
	for r in realms:
		if r["id"] == realm_id:
			realm = r
	if realm == null:
		return {"result": "TICKET_UNKNOWN_REALM"}
	if realm["status"] == Opcodes.RealmStatus.REALM_OFFLINE:
		return {"result": "TICKET_REALM_OFFLINE"}
	var ticket := Crypto.new().generate_random_bytes(32)
	tickets[ticket.hex_encode()] = {"account": session_tokens[token], "realm_id": realm_id}
	return {"result": "TICKET_OK", "ticket": ticket.hex_encode(), "address": "127.0.0.1", "port": WORLD_PORT, "expires_in": 60}


func _auth_session(fields: Dictionary, conn: Dictionary) -> Dictionary:
	var reply := {"result": Opcodes.AuthResult.AUTH_OK, "access_level": 0, "reconnect_ticket": PackedByteArray()}
	var key: String = fields["ticket"].hex_encode()
	if fields["client_version"] != Opcodes.PROTOCOL_VERSION:
		reply["result"] = Opcodes.AuthResult.AUTH_VERSION_INVALID
	elif not tickets.has(key):
		reply["result"] = Opcodes.AuthResult.AUTH_INVALID_TICKET
	else:
		conn["account"] = tickets[key]["account"]
		conn["state"] = Opcodes.STATE_AUTHENTICATED
		tickets.erase(key)  # one use only (R21)
		reply["reconnect_ticket"] = Crypto.new().generate_random_bytes(32)
	return reply


func _char_enum(conn: Dictionary) -> Dictionary:
	var account: String = conn.get("account", "")
	var list := []
	for c in characters.get(account, []):
		list.append(_enum_entry(c))
	return {"characters": list, "last_guid": last_guid.get(account, 0)}


func _name_result(name: String) -> int:
	var result := NameRules.check(name)
	if result != Opcodes.CharCreateResult.CHAR_CREATE_SUCCESS:
		return result
	for account in characters:
		for c in characters[account]:
			if NameRules.key(c["name"]) == NameRules.key(name):
				return Opcodes.CharCreateResult.CHAR_CREATE_NAME_IN_USE
	return result


func _char_create(fields: Dictionary, conn: Dictionary) -> Dictionary:
	var reply := {"result": Opcodes.CharCreateResult.CHAR_CREATE_SUCCESS, "guid": 0}
	var account: String = conn.get("account", "")
	var race_id: int = fields["race_id"]
	var class_id: int = fields["class_id"]
	if GameData.race(race_id).is_empty() or GameData.klass(class_id).is_empty() or not GameData.is_allowed(race_id, class_id):
		reply["result"] = Opcodes.CharCreateResult.CHAR_CREATE_INVALID_RACE_CLASS
		return reply
	for slot in GameData.APPEARANCE_SLOTS:
		if fields[slot] >= GameData.appearance_options(race_id, slot):
			reply["result"] = Opcodes.CharCreateResult.CHAR_CREATE_INVALID_APPEARANCE
			return reply
	var name_result := _name_result(fields["name"])
	if name_result != Opcodes.CharCreateResult.CHAR_CREATE_SUCCESS:
		reply["result"] = name_result
		return reply
	if _active(account).size() >= MAX_CHARACTERS:
		reply["result"] = Opcodes.CharCreateResult.CHAR_CREATE_SERVER_LIMIT
		return reply
	var c := _add_character(account, NameRules.normalize(fields["name"]), race_id, class_id, 1)
	for slot in GameData.APPEARANCE_SLOTS:
		c[slot] = fields[slot]
	reply["guid"] = c["guid"]
	return reply


func _char_delete(fields: Dictionary, conn: Dictionary) -> Dictionary:
	var reply := {"result": Opcodes.CharDeleteResult.CHAR_DELETE_SUCCESS, "purge_at": 0}
	var c := _find(conn.get("account", ""), fields["guid"])
	if c.is_empty() or c["purge_at"] != 0 or fields["confirmation"] != "BORRAR":
		reply["result"] = Opcodes.CharDeleteResult.CHAR_DELETE_FAILED
	elif c["level"] >= DELETE_KEEP_LEVEL:
		c["purge_at"] = clock.call() + RESTORE_DAYS * 24 * 3600
		reply["purge_at"] = c["purge_at"]
	else:
		characters[conn["account"]].erase(c)
	return reply


func _player_login(fields: Dictionary, conn: Dictionary) -> Array:
	var c := _find(conn.get("account", ""), fields["guid"])
	if c.is_empty() or c["purge_at"] != 0:
		return [[Opcodes.SMSG_CHARACTER_LOGIN_FAILED, {"reason": Opcodes.CharLoginFailure.LOGIN_NO_CHARACTER}]]
	conn["guid"] = c["guid"]
	conn["state"] = Opcodes.STATE_IN_WORLD
	last_guid[conn["account"]] = c["guid"]
	conn["character"] = c
	conn["inputs"] = []
	conn["visible"] = {}
	conn["last_tick_msec"] = -1
	conn["chunk"] = Vector2i(-99999, -99999)
	var replies := [[Opcodes.SMSG_LOGIN_VERIFY_WORLD, {"map_id": c["map_id"], "x": c["x"], "y": c["y"], "facing": c["facing"]}]]
	if c["first_login"]:
		c["first_login"] = false
		replies.append([Opcodes.SMSG_FIRST_LOGIN_INTRO, {"race_id": c["race_id"], "intro_text_id": c["race_id"]}])
	replies.append([Opcodes.SMSG_OBJECT_CREATE, _create_fields(c, Opcodes.ObjectType.OBJECT_PLAYER)])
	replies.append_array(_unit_status(c))
	replies.append([Opcodes.SMSG_XP_STATE, _xp_state(c)])
	replies.append([Opcodes.SMSG_UNIT_STATS, _stats(c)])
	replies.append_array(_inventory_full(c))
	replies.append([Opcodes.SMSG_SPELLBOOK, _spellbook(c)])
	replies.append([Opcodes.SMSG_QUEST_LOG, _quest_log(c)])
	replies.append(_money(c, 0, Opcodes.MoneyReasonCode.MONEY_OTHER))
	if npcs.is_empty():
		_spawn_npcs(c["map_id"], Vector2(c["x"], c["y"]))
	replies.append_array(_world_updates(conn))
	replies.append_array(extra.login(c))
	replies.append_array(fame.login(c))
	return replies


## Called by the simulated transport every poll: runs the 50 ms ticks that
## have passed and returns what the server would send to this connection.
func update(conn: Dictionary, now_msec: int) -> Array:
	if conn.get("state", 0) != Opcodes.STATE_IN_WORLD or not conn.has("character"):
		return []
	if conn["last_tick_msec"] < 0:
		conn["last_tick_msec"] = now_msec
	var tick_ms := int(Movement.TICK_SECONDS * 1000)
	var replies := []
	while now_msec - conn["last_tick_msec"] >= tick_ms:
		conn["last_tick_msec"] += tick_ms
		conn["tick"] = conn.get("tick", 0) + 1
		replies.append_array(_tick(conn))
	return replies


func _tick(conn: Dictionary) -> Array:
	var c: Dictionary = conn["character"]
	var replies := []
	var walkable := func(tx: int, ty: int) -> bool: return world.is_walkable(c["map_id"], tx, ty)
	# One input per tick, in order, like the real server (none while lying dead).
	if c.get("dead", false) and not c.get("ghost", false):
		conn["inputs"].clear()
	if not conn["inputs"].is_empty():
		var input: Array = conn["inputs"].pop_front()
		var water: Callable = (func(tx: int, ty: int) -> bool: return world.is_water(c["map_id"], tx, ty)) 				if Movement.rules_v2() else Callable()
		var from := Vector2(c["x"], c["y"])
		var speed := Movement.speed_for(from, PLAYER_SPEED, input[2], water)
		var pos := Movement.step(from, input[1], PLAYER_SPEED, walkable, Movement.TICK_SECONDS, input[2], water)
		c["x"] = pos.x
		c["y"] = pos.y
		c["facing"] = Movement.facing_for(input[1], c["facing"])
		replies.append([Opcodes.SMSG_MOVE_ACK, {"sequence": input[0], "x": pos.x, "y": pos.y, "speed": speed}])
	for npc in npcs:
		if not npc.get("dead", false) and npc.get("fighting", 0) == 0 and not npc.get("fixed", false):
			_move_npc(npc, conn["tick"])
	replies.append_array(_combat_tick(conn))
	replies.append_array(extra.tick(c))
	replies.append_array(_world_updates(conn))
	for npc in npcs:
		if conn["visible"].has(npc["guid"]):
			replies.append([Opcodes.SMSG_MOVE_UPDATE, {"guid": npc["guid"], "x": npc["x"], "y": npc["y"],
				"facing": npc["facing"], "moving": int(npc["direction"] != 0), "server_tick": conn["tick"]}])
	return replies


## New chunks when the player changes chunk; create and destroy blocks when
## entities enter or leave the view radius.
func _world_updates(conn: Dictionary) -> Array:
	var c: Dictionary = conn["character"]
	var replies := []
	var here := Vector2i(floori(c["x"] / MockWorld.CHUNK), floori(c["y"] / MockWorld.CHUNK))
	if here != conn["chunk"]:
		var first: bool = conn["chunk"].x == -99999
		conn["chunk"] = here
		var seen: Dictionary = c.get("seen_chunks", {})
		c["seen_chunks"] = seen
		if not seen.has(here) and not first:
			replies.append_array(_give_xp(c, EXPLORATION_XP, Opcodes.XpGainSource.XP_SOURCE_EXPLORATION))
		seen[here] = true
		var list := []
		for dy in range(-VIEW_CHUNKS, VIEW_CHUNKS + 1):
			for dx in range(-VIEW_CHUNKS, VIEW_CHUNKS + 1):
				list.append({"cx": here.x + dx, "cy": here.y + dy, "version": MockWorld.VERSION})
		replies.append([Opcodes.SMSG_CHUNK_AVAILABLE, {"map_id": c["map_id"], "chunks": list}])
	var me := Vector2(c["x"], c["y"])
	for npc in npcs:
		var near: bool = npc["map_id"] == c["map_id"] and me.distance_to(Vector2(npc["x"], npc["y"])) < VIEW_RADIUS
		if near and not conn["visible"].has(npc["guid"]):
			conn["visible"][npc["guid"]] = true
			replies.append([Opcodes.SMSG_OBJECT_CREATE, _create_fields(npc, npc["type"])])
			replies.append_array(_unit_status(npc))
		elif not near and conn["visible"].has(npc["guid"]):
			conn["visible"].erase(npc["guid"])
			replies.append([Opcodes.SMSG_OBJECT_DESTROY, {"guid": npc["guid"]}])
	return replies


func _chunk_request(fields: Dictionary, conn: Dictionary) -> Array:
	var replies := []
	if not conn.has("chunk"):
		return replies
	for wanted in fields["chunks"]:
		var near: bool = absi(wanted["cx"] - conn["chunk"].x) <= VIEW_CHUNKS and absi(wanted["cy"] - conn["chunk"].y) <= VIEW_CHUNKS
		if near:  # only chunks in the player's radius, like the real server
			replies.append([Opcodes.SMSG_CHUNK_DATA, world.chunk(fields["map_id"], wanted["cx"], wanted["cy"])])
	return replies


func _spawn_npcs(map_id: int, around: Vector2) -> void:
	var rng := RandomNumberGenerator.new()
	rng.seed = 7
	# [name, type, race, class, template_id] (creature templates are provisional until spec 08 data exists)
	var specs := [["Bruma", Opcodes.ObjectType.OBJECT_PLAYER, 3, 9, 0], ["Hermano Anselmo", Opcodes.ObjectType.OBJECT_NPC, 1, 5, 3],
		["Mercadera Inés", Opcodes.ObjectType.OBJECT_NPC, 1, 4, 4], ["Jabalí", Opcodes.ObjectType.OBJECT_CREATURE, 0, 0, 1],
		["Jabalí", Opcodes.ObjectType.OBJECT_CREATURE, 0, 0, 1], ["Lobo gris", Opcodes.ObjectType.OBJECT_CREATURE, 0, 0, 2]]
	for spec in specs:
		var pos := around + Vector2(rng.randf_range(-6, 6), rng.randf_range(-6, 6))
		npcs.append({"guid": next_npc_guid, "name": spec[0], "type": spec[1], "race_id": spec[2], "class_id": spec[3], "template_id": spec[4],
			"level": rng.randi_range(1, 4), "map_id": map_id, "x": pos.x, "y": pos.y, "facing": 0, "direction": 0,
			"home": pos, "body_type": 0, "skin_tone": 1, "head": 0, "hair_style": 2, "hair_color": 3, "beard": 0})
		if spec[1] == Opcodes.ObjectType.OBJECT_NPC:
			npcs.back()["fixed"] = true  # NPCs stay put
			npcs.back()["vendor"] = spec[0].begins_with("Mercadera")
			npcs.back()["quest_giver"] = spec[0].begins_with("Hermano")
			npcs.back()["trainer"] = spec[0].begins_with("Hermano")  # once his quest is done
		next_npc_guid += 1


## Wander: walk a few seconds in a random direction, rest, stay near home.
func _move_npc(npc: Dictionary, tick: int) -> void:
	if tick % 40 == npc["guid"] % 40:
		var rng := RandomNumberGenerator.new()
		rng.seed = npc["guid"] * 31 + tick
		npc["direction"] = 0 if rng.randf() < 0.4 else rng.randi_range(1, 8)
		if Vector2(npc["x"], npc["y"]).distance_to(npc["home"]) > 8.0:
			npc["direction"] = Movement.direction_from_vector(npc["home"] - Vector2(npc["x"], npc["y"]))
	if npc["direction"] != 0:
		var walkable := func(tx: int, ty: int) -> bool: return world.is_walkable(npc["map_id"], tx, ty)
		var pos := Movement.step(Vector2(npc["x"], npc["y"]), npc["direction"], 2.0, walkable)
		npc["x"] = pos.x
		npc["y"] = pos.y
		npc["facing"] = Movement.facing_for(npc["direction"], npc["facing"])


func _create_fields(o: Dictionary, type: int) -> Dictionary:
	var faction := GameData.faction_of(o["race_id"]) if o["race_id"] > 0 else 0
	return {"guid": o["guid"], "type": type, "template_id": o.get("template_id", 0), "name": o["name"], "level": o["level"], "faction": faction,
		"race_id": o["race_id"], "class_id": o["class_id"], "body_type": o["body_type"], "skin_tone": o["skin_tone"],
		"head": o["head"], "hair_style": o["hair_style"], "hair_color": o["hair_color"], "beard": o["beard"],
		"x": o["x"], "y": o["y"], "facing": o["facing"], "speed": PLAYER_SPEED if type == Opcodes.ObjectType.OBJECT_PLAYER else 2.0,
		"is_ghost": int(o.get("ghost", false))}


func _add_character(account: String, name: String, race_id: int, class_id: int, level: int) -> Dictionary:
	var start: Array = START_POSITIONS[race_id]
	var c := {"guid": next_guid, "name": name, "race_id": race_id, "class_id": class_id, "level": level, "zone_id": race_id,
		"body_type": 0, "skin_tone": 0, "head": 0, "hair_style": 0, "hair_color": 0, "beard": 0,
		"at_login": 0, "banned": 0, "purge_at": 0,
		"map_id": start[0], "x": start[1], "y": start[2], "facing": start[3], "first_login": level == 1}
	next_guid += 1
	if not characters.has(account):
		characters[account] = []
	characters[account].append(c)
	return c


func _find(account: String, guid: int) -> Dictionary:
	for c in characters.get(account, []):
		if c["guid"] == guid:
			return c
	return {}


func _active(account: String) -> Array:
	return characters.get(account, []).filter(func(c: Dictionary) -> bool: return c["purge_at"] == 0)


func _enum_entry(c: Dictionary) -> Dictionary:
	var entry := {}
	for field in Opcodes.FIELDS[Opcodes.SMSG_CHAR_ENUM][0][2]:
		entry[field[0]] = c[field[0]]
	return entry


# --- Health, power, experience and stats (03, 04) ---------------------------

## SMSG_UNIT_HEALTH (03) of a unit; creates its health and power the first time.
func _unit_status(o: Dictionary) -> Array:
	var level: int = o["level"]
	var max_health := 40 + level * 18
	o["health_max"] = max_health
	o["health"] = mini(o.get("health", max_health), max_health)
	if not o.has("power_type"):
		var power_type: int = CLASS_POWER.get(o.get("class_id", 0), 0)
		var power_max := 0 if power_type == 0 else (60 + level * 20 if power_type == POWER_MANA else 100)
		o["power_type"] = power_type
		o["power_max"] = power_max
		o["power"] = 0 if power_type == POWER_RAGE else power_max
	return [[Opcodes.SMSG_UNIT_HEALTH, {"guid": o["guid"], "health": o["health"], "max_health": max_health,
		"power_type": o["power_type"], "power": o["power"], "max_power": o["power_max"], "secondary_power": 0}]]


func _xp_state(c: Dictionary) -> Dictionary:
	return {"level": c["level"], "max_level": 60, "xp": c.get("xp", 0), "xp_to_next": XP_PER_LEVEL * c["level"], "rest_xp": 150,
		"rest_state": Opcodes.RestState.REST_STATE_RESTING}


func _give_xp(c: Dictionary, amount: int, source: int) -> Array:
	c["xp"] = c.get("xp", 0) + amount
	var replies := [[Opcodes.SMSG_XP_GAINED, {"amount": amount, "source": source, "source_ref": 0, "rest_bonus": 0, "racial_bonus": 0,
		"group_bonus": 0, "xp": c["xp"], "rest_xp": 150}]]
	while c["xp"] >= XP_PER_LEVEL * c["level"]:
		c["xp"] -= XP_PER_LEVEL * c["level"]
		c["level"] += 1
		c.erase("health")
		replies.append([Opcodes.SMSG_LEVELUP_INFO, {"new_level": c["level"], "health_delta": 18, "power_delta": 20,
			"stat_deltas": [{"delta": 2}, {"delta": 2}, {"delta": 2}, {"delta": 1}, {"delta": 1}], "new_spells_available": 1, "talent_points": int(c["level"] % 10 == 0)}])
		replies.append([Opcodes.SMSG_LEVELUP_VISUAL, {"guid": c["guid"], "new_level": c["level"]}])
		replies.append_array(_unit_status(c))
		replies.append([Opcodes.SMSG_UNIT_STATS, _stats(c)])
	replies.append([Opcodes.SMSG_XP_STATE, _xp_state(c)])
	return replies


## SMSG_UNIT_STATS (03): the character sheet.
func _stats(c: Dictionary) -> Dictionary:
	var level: int = c["level"]
	var list := []
	for stat in 5:
		var base: int = 18 + level * 2 + (stat * 3 + int(c["class_id"])) % 7
		list.append({"base": base, "total": base + (2 if stat == c["class_id"] % 5 else 0)})
	return {"power_type": CLASS_POWER.get(c["class_id"], 0), "secondary_power_type": 0, "stats": list,
		"max_health": 40 + level * 18, "max_power": 100, "armor": 30 + level * 12, "attack_power": 20 + level * 4,
		"ranged_attack_power": 10 + level * 2, "spell_power": level * 3, "crit_melee": 5.0 + level * 0.1, "crit_ranged": 5.0,
		"crit_spell": 5.0, "dodge": 3.0 + level * 0.05, "parry": 5.0, "block": 0.0, "block_value": 0, "haste": 0.0,
		"hit_melee": 0.0, "hit_spell": 0.0, "mana_per_5": 0, "resistances": [{"value": 0}, {"value": 0}, {"value": 0}, {"value": 0}, {"value": 0}, {"value": 0}]}


# --- Chat (14) ----------------------------------------------------------------

func _chat(fields: Dictionary, conn: Dictionary) -> Array:
	if not conn.has("character"):
		return []
	var c: Dictionary = conn["character"]
	var text: String = fields["text"].strip_edges()
	var restricted := -1
	if text.length() > 255:
		restricted = Opcodes.ChatRestriction.CHAT_RESTRICTED_TOO_LONG
	elif text == conn.get("last_text", "") and conn.get("repeat", 0) >= 2:
		restricted = Opcodes.ChatRestriction.CHAT_RESTRICTED_DUPLICATE
	else:
		for word in FILTER:
			if NameRules.key(text).contains(word):
				restricted = Opcodes.ChatRestriction.CHAT_RESTRICTED_FILTERED
	conn["repeat"] = conn.get("repeat", 0) + 1 if text == conn.get("last_text", "") else 0
	conn["last_text"] = text
	if restricted >= 0:
		return [[Opcodes.SMSG_CHAT_RESTRICTED, {"reason": restricted, "seconds_left": 0}]]
	var type: int = fields["chat_type"]
	if type == Opcodes.ChatMsgType.CHAT_MSG_WHISPER:
		var target: String = fields["target_name"]
		var npc_player := npcs.filter(func(n: Dictionary) -> bool:
			return n["type"] == Opcodes.ObjectType.OBJECT_PLAYER and NameRules.key(n["name"]) == NameRules.key(target))
		if npc_player.is_empty():
			return [[Opcodes.SMSG_CHAT_PLAYER_NOT_AVAILABLE, {"target_name": target}]]
		var n: Dictionary = npc_player[0]
		return [[Opcodes.SMSG_MESSAGECHAT, _message(Opcodes.ChatMsgType.CHAT_MSG_WHISPER_INFORM, 0, 0, n["name"], text)],
			[Opcodes.SMSG_MESSAGECHAT, _message(Opcodes.ChatMsgType.CHAT_MSG_WHISPER, 0, n["guid"], n["name"], "Ahora no puedo, estoy recogiendo hierbas.")]]
	var replies := [[Opcodes.SMSG_MESSAGECHAT, _message(type, fields["channel_id"], c["guid"], c["name"], text)]]
	if type == Opcodes.ChatMsgType.CHAT_MSG_SAY and text.ends_with("?"):
		replies.append([Opcodes.SMSG_MESSAGECHAT, _message(Opcodes.ChatMsgType.CHAT_MSG_SAY, 0, next_npc_guid - 4, "Bruma", "¡Yo voy! Nos vemos en la campana.")])
	return replies


func _message(type: int, channel_id: int, sender_guid: int, sender_name: String, text: String) -> Dictionary:
	next_message_id += 1
	return {"message_id": next_message_id, "chat_type": type, "channel_id": channel_id, "sender_guid": sender_guid,
		"sender_name": sender_name, "sender_flags": 0, "language_garbled": 0, "text": text}


# --- Breaches (18) --------------------------------------------------------------

func _battle_state(conn: Dictionary) -> Dictionary:
	if battle.is_empty():
		# Next bell at 00, 06, 12 or 18 UTC (the real server uses Europe/Madrid).
		var now: int = clock.call()
		var bell := (now / 21600 + 1) * 21600
		battle = {"battle_id": 1, "bell_at_utc": bell, "brechas": [
			{"brecha_id": 1, "region_id": 11, "owner": 2, "category_id": 1, "in_grace": 0, "own_estimate": Opcodes.BattleEstimate.BATTLE_ESTIMATE_PLENTY},
			{"brecha_id": 2, "region_id": 12, "owner": 1, "category_id": 2, "in_grace": 1, "own_estimate": Opcodes.BattleEstimate.BATTLE_ESTIMATE_FEW},
			{"brecha_id": 3, "region_id": 13, "owner": 2, "category_id": 1, "in_grace": 0, "own_estimate": Opcodes.BattleEstimate.BATTLE_ESTIMATE_MANY},
		]}
	var c: Dictionary = conn.get("character", {})
	var faction := GameData.faction_of(c.get("race_id", 1))
	var choice: Array = c.get("battle_choice", [0, Opcodes.BattleSide.BATTLE_SIDE_ATTACK])
	var list := []
	for b in battle["brechas"]:
		var entry: Dictionary = b.duplicate()
		entry["can_attack"] = int(b["owner"] != faction)
		entry["can_defend"] = int(b["owner"] == faction)
		list.append(entry)
	var left := maxi(0, battle["bell_at_utc"] - int(clock.call()))
	return {"battle_id": battle["battle_id"], "status": Opcodes.BattleStatus.BATTLE_OPEN if left > 300 else Opcodes.BattleStatus.BATTLE_LOCKED,
		"bell_at_utc": battle["bell_at_utc"], "seconds_left": left, "brechas": list,
		"choice_brecha_id": choice[0], "choice_side": choice[1], "choice_mode": Opcodes.BattleDruidMode.BATTLE_MODE_NONE, "choice_supplies": []}


func _battle_choose(fields: Dictionary, conn: Dictionary) -> Dictionary:
	var reply := {"result": Opcodes.BattleChoiceResult.BATTLE_CHOICE_OK, "battle_id": 1, "brecha_id": fields["brecha_id"],
		"side": fields["side"], "druid_mode": fields["druid_mode"]}
	var state := _battle_state(conn)
	var c: Dictionary = conn["character"]
	var target := {}
	for b in state["brechas"]:
		if b["brecha_id"] == fields["brecha_id"]:
			target = b
	if state["status"] != Opcodes.BattleStatus.BATTLE_OPEN:
		reply["result"] = Opcodes.BattleChoiceResult.BATTLE_CHOICE_LOCKED
	elif c["level"] < BATTLE_MIN_LEVEL:
		reply["result"] = Opcodes.BattleChoiceResult.BATTLE_CHOICE_LEVEL_TOO_LOW
	elif target.is_empty() or (fields["side"] == Opcodes.BattleSide.BATTLE_SIDE_ATTACK and target["can_attack"] == 0) \
			or (fields["side"] == Opcodes.BattleSide.BATTLE_SIDE_DEFENSE and target["can_defend"] == 0):
		reply["result"] = Opcodes.BattleChoiceResult.BATTLE_CHOICE_INVALID_BRECHA
	else:
		c["battle_choice"] = [fields["brecha_id"], fields["side"]]
	if reply["result"] != Opcodes.BattleChoiceResult.BATTLE_CHOICE_OK:
		var old: Array = c.get("battle_choice", [0, 0])
		reply["brecha_id"] = old[0]  # the saved choice, unchanged
	return reply


# --- Items and inventory (09, 10) --------------------------------------------

## Item templates of the mock (the real ones live in the world database).
## Stat types (09): 1 attack, 2 defence, 3 energy, 4 health, 5 crit, 6 recovery.
const ITEMS := {
	101: {"name": "Espada de hierro", "quality": 1, "item_class": 2, "item_subclass": 7, "inventory_type": 13, "required_level": 1,
		"item_level": 5, "max_stack": 1, "sell_price": 120, "icon_key": "icon.sword@iron", "armor": 0, "damage_min": 4, "damage_max": 9,
		"weapon_speed_ms": 2400, "max_durability": 40, "bonding": 0, "stats": [{"type": 1, "value": 2}], "description": ""},
	102: {"name": "Jubón de cuero curtido", "quality": 2, "item_class": 4, "item_subclass": 2, "inventory_type": 5, "required_level": 5,
		"item_level": 8, "max_stack": 1, "sell_price": 210, "icon_key": "icon.armor_leather@jerkin_apprentice", "armor": 38, "damage_min": 0,
		"damage_max": 0, "weapon_speed_ms": 0, "max_durability": 60, "bonding": 2, "stats": [{"type": 2, "value": 2}, {"type": 4, "value": 10}],
		"description": "Cosido en San Borondón."},
	103: {"name": "Ungüento de caléndula", "quality": 1, "item_class": 0, "item_subclass": 1, "inventory_type": 0, "required_level": 1,
		"item_level": 3, "max_stack": 20, "sell_price": 5, "icon_key": "icon.bandage@salve", "armor": 0, "damage_min": 0, "damage_max": 0,
		"weapon_speed_ms": 0, "max_durability": 0, "bonding": 0, "stats": [], "description": "Lo preparaban los clérigos durante la peste."},
	104: {"name": "Mineral de hierro", "quality": 1, "item_class": 7, "item_subclass": 7, "inventory_type": 0, "required_level": 1,
		"item_level": 5, "max_stack": 20, "sell_price": 2, "icon_key": "icon.ore@iron", "armor": 0, "damage_min": 0, "damage_max": 0,
		"weapon_speed_ms": 0, "max_durability": 0, "bonding": 0, "stats": [], "description": ""},
	105: {"name": "Pico de minero", "quality": 1, "item_class": 2, "item_subclass": 14, "inventory_type": 0, "required_level": 1,
		"item_level": 1, "max_stack": 1, "sell_price": 8, "icon_key": "icon.tool@pickaxe", "armor": 0, "damage_min": 0, "damage_max": 0,
		"weapon_speed_ms": 0, "max_durability": 0, "bonding": 0, "stats": [], "description": "Herramienta de Minería."},
}
const BACKPACK_START := 21
const BACKPACK_END := 36
var next_item_guid := 5000


## SMSG_ITEM_QUERY_RESPONSE: every field, with found = 0 for unknown entries.
func _item_template(entry: int) -> Dictionary:
	var t := {"entry": entry, "found": 0, "name": "", "description": "", "quality": 0, "item_class": 0, "item_subclass": 0,
		"inventory_type": 0, "item_level": 0, "required_level": 0, "allowed_classes": 0, "allowed_races": 0, "bonding": 0,
		"max_stack": 1, "max_count": 0, "unique_equipped": 0, "bag_slots": 0, "buy_price": 0, "sell_price": 0, "armor": 0,
		"block": 0, "damage_min": 0, "damage_max": 0, "weapon_speed_ms": 0, "max_durability": 0, "stats": [], "icon_key": "",
		"display_id": 0, "flags": 0}
	if ITEMS.has(entry):
		t.merge(ITEMS[entry], true)
		t["found"] = 1
	return t


func _inventory_of(c: Dictionary) -> Dictionary:
	if not c.has("inventory"):
		var inv := {}
		for s in [[14, 101, 1], [21, 102, 1], [22, 103, 5], [23, 104, 12], [24, 105, 1]]:
			next_item_guid += 1
			var max_d: int = ITEMS[s[1]]["max_durability"]
			inv[s[0]] = {"slot": s[0], "item_guid": next_item_guid, "entry": s[1], "count": s[2], "durability": max_d, "max_durability": max_d}
		c["inventory"] = inv
	return c["inventory"]


## One inventory slot as the protocol sends it (item_guid 0 = empty).
func _wire(item: Dictionary, slot: int) -> Dictionary:
	if item.is_empty():
		return {"container": 0, "slot": slot, "item_guid": 0, "item_id": 0, "count": 0}
	return {"container": 0, "slot": slot, "item_guid": item["item_guid"], "item_id": item["entry"], "count": item["count"]}


func _instance_data(item: Dictionary) -> Array:
	return [Opcodes.SMSG_ITEM_INSTANCE_DATA, {"item_guid": item["item_guid"], "entry": item["entry"], "count": item["count"],
		"durability": item["durability"], "max_durability": item["max_durability"], "bound": 0, "charges": 0, "creator_guid": 0}]


func _inventory_full(c: Dictionary) -> Array:
	var inv := _inventory_of(c)
	var slots := []
	var replies := []
	for slot in inv:
		slots.append(_wire(inv[slot], slot))
		replies.append(_instance_data(inv[slot]))
	return [[Opcodes.SMSG_INVENTORY_FULL, {"containers": [{"container": 0, "size": BACKPACK_END + 1}], "slots": slots}]] + replies


func _inventory_request(opcode: int, f: Dictionary, conn: Dictionary) -> Array:
	if not conn.has("character"):
		return []
	var inv := _inventory_of(conn["character"])
	var rid: int = f["request_id"]
	var fail := func(error: int) -> Array: return [[Opcodes.SMSG_INVENTORY_ERROR, {"request_id": rid, "error": error}]]
	var done := func(changed: Array) -> Array:
		var slots := []
		for slot in changed:
			slots.append(_wire(inv.get(slot, {}), slot))
		return [[Opcodes.SMSG_INVENTORY_UPDATE, {"request_id": rid, "containers": [], "slots": slots}]]
	var src_slot: int = f.get("src_slot", f.get("slot", 0))
	var src: Dictionary = inv.get(src_slot, {})
	if src.is_empty() or src["item_guid"] != f.get("src_item_guid", f.get("item_guid", 0)):
		return fail.call(Opcodes.InventoryError.INV_ITEM_NOT_FOUND)
	var template: Dictionary = ITEMS[src["entry"]]
	var dst_slot := -1
	match opcode:
		Opcodes.CMSG_SWAP_ITEM:
			dst_slot = f["dst_slot"]
		Opcodes.CMSG_SPLIT_ITEM:
			dst_slot = f["dst_slot"]
			if f["count"] < 1 or f["count"] >= src["count"] or inv.has(dst_slot):
				return fail.call(Opcodes.InventoryError.INV_INVALID_COUNT)
			next_item_guid += 1
			var part: Dictionary = src.duplicate()
			part["item_guid"] = next_item_guid
			part["slot"] = dst_slot
			part["count"] = f["count"]
			src["count"] -= f["count"]
			inv[dst_slot] = part
			return done.call([src_slot, dst_slot])
		Opcodes.CMSG_EQUIP_ITEM:
			var allowed: Array = InventoryState.SLOTS_FOR_TYPE.get(template["inventory_type"], [])
			if allowed.is_empty():
				return fail.call(Opcodes.InventoryError.INV_NOT_EQUIPPABLE)
			if template["required_level"] > conn["character"]["level"]:
				return fail.call(Opcodes.InventoryError.INV_CANT_EQUIP_LEVEL)
			dst_slot = allowed[0]
			for s in allowed:
				if not inv.has(s):
					dst_slot = s
					break
		Opcodes.CMSG_AUTOSTORE_ITEM:
			for s in range(BACKPACK_START, BACKPACK_END + 1):
				if not inv.has(s):
					dst_slot = s
					break
			if dst_slot < 0:
				return fail.call(Opcodes.InventoryError.INV_FULL)
		Opcodes.CMSG_DESTROY_ITEM:
			if template["quality"] >= InventoryState.QUALITY_UNCOMMON and f["confirm"] == 0:
				return fail.call(Opcodes.InventoryError.INV_CONFIRM_REQUIRED)
			inv.erase(src_slot)
			return done.call([src_slot])
	# Move, swap or stack between src_slot and dst_slot.
	if dst_slot < InventoryState.EQUIPMENT_SLOTS and not InventoryState.SLOTS_FOR_TYPE.get(template["inventory_type"], []).has(dst_slot):
		return fail.call(Opcodes.InventoryError.INV_WRONG_SLOT)
	var dst: Dictionary = inv.get(dst_slot, {})
	if not dst.is_empty() and src_slot < InventoryState.EQUIPMENT_SLOTS \
			and not InventoryState.SLOTS_FOR_TYPE.get(ITEMS[dst["entry"]]["inventory_type"], []).has(src_slot):
		return fail.call(Opcodes.InventoryError.INV_WRONG_SLOT)
	if not dst.is_empty() and dst["entry"] == src["entry"] and template["max_stack"] > 1:
		var moved := mini(src["count"], template["max_stack"] - dst["count"])
		dst["count"] += moved
		src["count"] -= moved
		if src["count"] == 0:
			inv.erase(src_slot)
		return done.call([dst_slot, src_slot])
	inv.erase(src_slot)
	src["slot"] = dst_slot
	inv[dst_slot] = src
	if not dst.is_empty():
		dst["slot"] = src_slot
		inv[src_slot] = dst
	return done.call([dst_slot, src_slot])


# --- Combat (05) ---------------------------------------------------------------

func _attack_start(f: Dictionary, conn: Dictionary) -> Array:
	var npc := _npc(f["target_guid"])
	if npc.get("dead", false):
		return [[Opcodes.SMSG_ATTACK_SWING_ERROR, {"reason": Opcodes.AttackSwingError.SWING_DEAD_TARGET}]]
	if not conn.has("character") or not _can_attack(conn["character"], npc):
		return [[Opcodes.SMSG_ATTACK_SWING_ERROR, {"reason": Opcodes.AttackSwingError.SWING_CANT_ATTACK}]]
	var me: int = conn["character"]["guid"]
	conn["attacking"] = npc["guid"]
	conn["next_swing"] = conn.get("tick", 0)  # the first swing waits for range, not for the timer
	npc["fighting"] = me
	var replies := [[Opcodes.SMSG_ATTACK_START, {"attacker_guid": me, "victim_guid": npc["guid"]}]]
	if not conn.get("in_combat", false):
		conn["in_combat"] = true
		replies.append([Opcodes.SMSG_COMBAT_STATE, {"in_combat": 1}])
	return replies


## The same rules as Combat::can_attack in the server (05, decision 28).
func _can_attack(c: Dictionary, npc: Dictionary) -> bool:
	if npc.is_empty() or npc["type"] == Opcodes.ObjectType.OBJECT_GAMEOBJECT:
		return false
	var allowed: bool = GameData.faction_of(c["race_id"]) != GameData.faction_of(npc["race_id"])
	if npc["type"] == Opcodes.ObjectType.OBJECT_PLAYER:
		allowed = allowed and contested and mini(c["level"], npc["level"]) >= PVP_MIN_LEVEL
	return allowed


func _attack_stop(conn: Dictionary) -> Array:
	if conn.get("attacking", 0) == 0 or not conn.has("character"):
		return []
	var victim: int = conn["attacking"]
	conn["attacking"] = 0
	return [[Opcodes.SMSG_ATTACK_STOP, {"attacker_guid": conn["character"]["guid"], "victim_guid": victim}]]


func _npc(guid: int) -> Dictionary:
	for npc in npcs:
		if npc["guid"] == guid:
			return npc
	return {}


## One combat tick: our swings, the creature's swings, deaths and respawns.
func _combat_tick(conn: Dictionary) -> Array:
	var replies := []
	var c: Dictionary = conn["character"]
	var tick: int = conn["tick"]
	var rng := RandomNumberGenerator.new()
	rng.seed = tick * 7919 + c["guid"]
	var target := _npc(conn.get("attacking", 0))
	if not target.is_empty() and tick >= conn.get("next_swing", 0):
		if Vector2(c["x"], c["y"]).distance_to(Vector2(target["x"], target["y"])) > MELEE_RANGE:
			replies.append([Opcodes.SMSG_ATTACK_SWING_ERROR, {"reason": Opcodes.AttackSwingError.SWING_NOT_IN_RANGE}])
			conn["next_swing"] = tick + 10  # try again in half a second
		else:
			conn["next_swing"] = tick + SWING_TICKS
			replies.append_array(_swing(c, target, rng, 4, 9))
			if target["health"] <= 0:
				replies.append_array(_creature_died(conn, target))
	for npc in npcs:
		if npc.get("fighting", 0) == c["guid"] and not npc.get("dead", false) and tick % CREATURE_SWING_TICKS == npc["guid"] % CREATURE_SWING_TICKS:
			if Vector2(c["x"], c["y"]).distance_to(Vector2(npc["x"], npc["y"])) <= MELEE_RANGE + 0.5:
				replies.append_array(_swing(npc, c, rng, 1, 4))
				if c["health"] <= 0 and not c.get("dead", false):
					replies.append_array(_player_died(conn, npc))
		if npc.get("dead", false) and tick >= npc["respawn_at"]:
			replies.append([Opcodes.SMSG_OBJECT_DESTROY, {"guid": npc["guid"]}])  # the corpse goes
			npc.erase("loot")
			npc["dead"] = false
			npc.erase("health")
			npc["x"] = npc["home"].x
			npc["y"] = npc["home"].y
			conn["visible"].erase(npc["guid"])  # it will be created again by the visibility pass
	return replies


func _swing(attacker: Dictionary, victim: Dictionary, rng: RandomNumberGenerator, low: int, high: int) -> Array:
	var roll := rng.randf()
	var hit := Opcodes.AttackHitResult.HIT_NORMAL
	var amount := rng.randi_range(low, high)
	if roll < 0.08:
		hit = Opcodes.AttackHitResult.HIT_MISS
		amount = 0
	elif roll < 0.13:
		hit = Opcodes.AttackHitResult.HIT_DODGE
		amount = 0
	elif roll > 0.9:
		hit = Opcodes.AttackHitResult.HIT_CRIT
		amount *= 2
	_unit_status(victim)  # makes sure it has health
	victim["health"] = maxi(0, victim["health"] - amount)
	return [[Opcodes.SMSG_DAMAGE_LOG, {"attacker_guid": attacker["guid"], "victim_guid": victim["guid"], "spell_id": 0, "amount": amount,
		"school": 0, "hit_result": hit, "critical": int(hit == Opcodes.AttackHitResult.HIT_CRIT), "blocked": 0, "overkill": 0}]] + _unit_status(victim)


func _creature_died(conn: Dictionary, npc: Dictionary) -> Array:
	var c: Dictionary = conn["character"]
	npc["dead"] = true
	npc["fighting"] = 0
	npc["respawn_at"] = conn["tick"] + RESPAWN_TICKS
	if npc["type"] == Opcodes.ObjectType.OBJECT_PLAYER:  # no loot nor experience
		conn["attacking"] = 0
		conn["in_combat"] = false
		return [[Opcodes.SMSG_ATTACK_STOP, {"attacker_guid": c["guid"], "victim_guid": npc["guid"]}],
			[Opcodes.SMSG_UNIT_DIED, {"guid": npc["guid"], "killer_guid": c["guid"]}],
			[Opcodes.SMSG_COMBAT_STATE, {"in_combat": 0}]]
	npc["loot"] = {"loot_id": npc["guid"] % 100000 + conn["tick"], "money": 37 + npc["level"] * 11,
		"items": [{"loot_slot": 0, "entry": 104, "count": 2, "state": Opcodes.LootSlotState.LOOT_SLOT_AVAILABLE}]}
	conn["attacking"] = 0
	conn["in_combat"] = false
	var replies := [[Opcodes.SMSG_ATTACK_STOP, {"attacker_guid": c["guid"], "victim_guid": npc["guid"]}],
		[Opcodes.SMSG_UNIT_DIED, {"guid": npc["guid"], "killer_guid": c["guid"]}],
		[Opcodes.SMSG_LOOT_AVAILABLE, {"target_guid": npc["guid"], "lootable": 1}],
		[Opcodes.SMSG_COMBAT_STATE, {"in_combat": 0}]]
	replies.append_array(_give_xp(c, 40 + npc["level"] * 10, Opcodes.XpGainSource.XP_SOURCE_CREATURE))
	replies.append_array(_quest_kill(c, npc))
	return replies


# --- Creatures (08), loot (12), death (07) ------------------------------------

func _creature_template(entry: int) -> Dictionary:
	var defensive := Opcodes.CreatureDisposition.CREATURE_DEFENSIVE
	var known := {1: ["Jabalí", "mob.boar", 0, defensive], 2: ["Lobo gris", "mob.wolf", 1, Opcodes.CreatureDisposition.CREATURE_AGGRESSIVE],
		3: ["Hermano Anselmo", "npc/trainer_seal", 0, defensive], 4: ["Mercadera Inés", "npc/vendor_seal", 0, defensive]}
	var t := {"entry": entry, "found": 0, "name": "", "subname": "", "creature_type": 0, "family": "", "rank": 0,
		"sprite_key": "", "combat_radius": 0.5, "npc_flags": 0, "disposition": Opcodes.CreatureDisposition.CREATURE_PASSIVE}
	if known.has(entry):
		t.merge({"found": 1, "name": known[entry][0], "sprite_key": known[entry][1], "rank": known[entry][2], "disposition": known[entry][3], "family": "beast" if entry <= 2 else ""}, true)
	return t


func _loot_open(f: Dictionary, conn: Dictionary) -> Array:
	var npc := _npc(f["target_guid"])
	var reply := {"target_guid": f["target_guid"], "loot_id": 0, "result": Opcodes.LootResult.LOOT_OK, "money": 0, "items": []}
	if npc.is_empty() or not npc.get("dead", false) or not npc.has("loot"):
		reply["result"] = Opcodes.LootResult.LOOT_NOT_FOUND
	elif Vector2(conn["character"]["x"], conn["character"]["y"]).distance_to(Vector2(npc["x"], npc["y"])) > LootController.OPEN_RANGE + 0.5:
		reply["result"] = Opcodes.LootResult.LOOT_TOO_FAR
	else:
		reply.merge(npc["loot"], true)
	return [[Opcodes.SMSG_LOOT_RESPONSE, reply]]


func _loot_take(opcode: int, f: Dictionary, conn: Dictionary) -> Array:
	var npc := {}
	for n in npcs:
		if n.has("loot") and n["loot"]["loot_id"] == f["loot_id"]:
			npc = n
	if npc.is_empty():
		return [[Opcodes.SMSG_LOOT_ACTION_FAILED, {"request_id": f.get("request_id", 0), "loot_id": f["loot_id"], "loot_slot": 0, "result": Opcodes.LootResult.LOOT_NOT_OPEN}]]
	var loot: Dictionary = npc["loot"]
	var replies := []
	if opcode == Opcodes.CMSG_LOOT_MONEY or opcode == Opcodes.CMSG_AUTOLOOT_ALL:
		if loot["money"] > 0:
			replies.append([Opcodes.SMSG_LOOT_MONEY_NOTIFY, {"amount": loot["money"], "shared": 0}])
			replies.append(_money(conn["character"], loot["money"], Opcodes.MoneyReasonCode.MONEY_LOOT))
			replies.append([Opcodes.SMSG_LOOT_MONEY_CLEARED, {"loot_id": loot["loot_id"]}])
			loot["money"] = 0
	if opcode == Opcodes.CMSG_AUTOSTORE_LOOT_ITEM or opcode == Opcodes.CMSG_AUTOLOOT_ALL:
		var inv := _inventory_of(conn["character"])
		for item in loot["items"].duplicate():
			if opcode == Opcodes.CMSG_AUTOSTORE_LOOT_ITEM and item["loot_slot"] != f["loot_slot"]:
				continue
			var slot := -1
			for s2 in range(BACKPACK_START, BACKPACK_END + 1):
				if not inv.has(s2):
					slot = s2
					break
			if slot < 0:
				replies.append([Opcodes.SMSG_LOOT_ACTION_FAILED, {"request_id": f.get("request_id", 0), "loot_id": loot["loot_id"], "loot_slot": item["loot_slot"], "result": Opcodes.LootResult.LOOT_INV_FULL}])
				continue
			next_item_guid += 1
			inv[slot] = {"slot": slot, "item_guid": next_item_guid, "entry": item["entry"], "count": item["count"], "durability": 0, "max_durability": 0}
			loot["items"].erase(item)
			replies.append([Opcodes.SMSG_LOOT_REMOVED, {"loot_id": loot["loot_id"], "loot_slot": item["loot_slot"]}])
			replies.append([Opcodes.SMSG_INVENTORY_UPDATE, {"request_id": 0, "containers": [], "slots": [_wire(inv[slot], slot)]}])
	if loot["money"] == 0 and loot["items"].is_empty():
		npc.erase("loot")
		replies.append([Opcodes.SMSG_LOOT_RELEASE, {"loot_id": f["loot_id"]}])
		replies.append([Opcodes.SMSG_LOOT_AVAILABLE, {"target_guid": npc["guid"], "lootable": 0}])
	return replies


## The player died (mock: when health reaches 0).
func _player_died(conn: Dictionary, killer: Dictionary) -> Array:
	var c: Dictionary = conn["character"]
	c["dead"] = true
	conn["attacking"] = 0
	conn["in_combat"] = false
	for npc in npcs:
		if npc.get("fighting", 0) == c["guid"]:
			npc["fighting"] = 0
	return [[Opcodes.SMSG_PLAYER_DIED, {"killer_guid": killer["guid"], "killer_type": Opcodes.KillerType.KILLER_CREATURE,
		"durability_lost_pct": 0, "auto_release_in_ms": 360000}], [Opcodes.SMSG_COMBAT_STATE, {"in_combat": 0}]]


func _repop(conn: Dictionary) -> Array:
	var c: Dictionary = conn["character"]
	if not c.get("dead", false):
		return [[Opcodes.SMSG_DEATH_ACTION_FAILED, {"error": Opcodes.DeathActionError.DEATH_ERR_NOT_DEAD, "wait_ms": 0}]]
	c["ghost"] = true
	c["corpse"] = Vector2(c["x"], c["y"])
	return [[Opcodes.SMSG_DEATH_RELEASE_LOC, {"map_id": c["map_id"], "x": c["x"], "y": c["y"]}],
		[Opcodes.SMSG_CORPSE_LOCATION, {"map_id": c["map_id"], "x": c["x"], "y": c["y"], "reclaim_in_ms": 3000}]]


func _reclaim(conn: Dictionary) -> Array:
	var c: Dictionary = conn["character"]
	if not c.get("ghost", false):
		return [[Opcodes.SMSG_DEATH_ACTION_FAILED, {"error": Opcodes.DeathActionError.DEATH_ERR_NOT_GHOST, "wait_ms": 0}]]
	c["dead"] = false
	c["ghost"] = false
	c["health"] = c["health_max"] / 2
	return [[Opcodes.SMSG_RESURRECTED, {"map_id": c["map_id"], "x": c["x"], "y": c["y"], "health": c["health"], "power": 0,
		"source": Opcodes.ResurrectSource.RESURRECT_CORPSE}]] + _unit_status(c)


# --- Spells (06) ----------------------------------------------------------------

func _spellbook(c: Dictionary) -> Dictionary:
	var list := []
	SpellState.info(0)  # loads the data
	for id in SpellState._data:
		if _knows(c, int(id)):
			list.append({"spell_id": int(id)})
	return {"spells": list, "cooldowns": [], "secondary_power": 0}


## Everything of its class up to its level, except what it has yet to learn.
func _knows(c: Dictionary, spell_id: int) -> bool:
	var info := SpellState.info(spell_id)
	return not info.is_empty() and info["class_id"] == c["class_id"] and info["level"] <= c["level"] and not c.get("to_learn", []).has(spell_id)


func _trainer_list(f: Dictionary, conn: Dictionary) -> Array:
	var c: Dictionary = conn["character"]
	var list := []
	for id in TRAINER_SPELLS:
		var info := SpellState.info(id)
		if info["class_id"] == c["class_id"]:
			var state := Opcodes.TrainerSpellState.TRAINER_SPELL_AVAILABLE
			if _knows(c, id):
				state = Opcodes.TrainerSpellState.TRAINER_SPELL_KNOWN
			elif c["level"] < info["level"]:
				state = Opcodes.TrainerSpellState.TRAINER_SPELL_LEVEL_TOO_LOW
			list.append({"spell_id": id, "cost_copper": TRAINER_SPELLS[id], "required_level": int(info["level"]), "state": state})
	return [] if list.is_empty() else [[Opcodes.SMSG_TRAINER_LIST, {"npc_guid": f["npc_guid"], "spells": list}]]


## Same order as the real one: the money, the spellbook and then the result.
func _trainer_buy(f: Dictionary, conn: Dictionary) -> Array:
	var c: Dictionary = conn["character"]
	var id: int = f["spell_id"]
	var replies := []
	var result := Opcodes.TrainerBuyResult.TRAINER_BUY_OK
	if not TRAINER_SPELLS.has(id) or SpellState.info(id)["class_id"] != c["class_id"]:
		result = Opcodes.TrainerBuyResult.TRAINER_BUY_NOT_AVAILABLE
	elif _knows(c, id):
		result = Opcodes.TrainerBuyResult.TRAINER_BUY_ALREADY_KNOWN
	elif c["level"] < SpellState.info(id)["level"]:
		result = Opcodes.TrainerBuyResult.TRAINER_BUY_LEVEL_TOO_LOW
	elif c.get("money", 2500) < TRAINER_SPELLS[id]:
		result = Opcodes.TrainerBuyResult.TRAINER_BUY_NOT_ENOUGH_MONEY
	else:
		c["to_learn"].erase(id)
		replies = [_money(c, -TRAINER_SPELLS[id], Opcodes.MoneyReasonCode.MONEY_TRAINING), [Opcodes.SMSG_SPELLBOOK, _spellbook(c)]]
	replies.append([Opcodes.SMSG_TRAINER_BUY_RESULT, {"spell_id": id, "result": result}])
	return replies


func _cast(f: Dictionary, conn: Dictionary) -> Array:
	if not conn.has("character"):
		return []
	var c: Dictionary = conn["character"]
	var info := SpellState.info(f["spell_id"])
	var fail := func(reason: int) -> Array:
		return [[Opcodes.SMSG_SPELL_FAILED, {"caster_guid": c["guid"], "cast_id": f["cast_id"], "spell_id": f["spell_id"], "reason": reason}]]
	if not _knows(c, f["spell_id"]):
		return fail.call(Opcodes.SpellFailReason.SPELL_FAILED_NOT_KNOWN)
	if conn.get("gcd_tick", -1) > conn.get("tick", 0):
		return fail.call(Opcodes.SpellFailReason.SPELL_FAILED_GCD_ACTIVE)
	var replies := []
	conn["gcd_tick"] = conn.get("tick", 0) + 30
	if info["target_type"] == "ENEMY":
		var target := _npc(f["target_guid"])
		if target.get("dead", false) or not _can_attack(c, target):
			return fail.call(Opcodes.SpellFailReason.SPELL_FAILED_BAD_TARGET)
		if Vector2(c["x"], c["y"]).distance_to(Vector2(target["x"], target["y"])) > maxf(1.6, float(info["range"]) + 0.5):
			return fail.call(Opcodes.SpellFailReason.SPELL_FAILED_OUT_OF_RANGE)
		replies.append([Opcodes.SMSG_SPELL_GO, {"caster_guid": c["guid"], "cast_id": f["cast_id"], "spell_id": f["spell_id"], "targets": [{"guid": target["guid"]}]}])
		var rng := RandomNumberGenerator.new()
		rng.seed = conn.get("tick", 0) * 31 + f["cast_id"]
		replies.append_array(_swing(c, target, rng, 8, 14))
		target["fighting"] = c["guid"]
		if target["health"] <= 0:
			replies.append_array(_creature_died(conn, target))
	else:
		replies.append([Opcodes.SMSG_SPELL_GO, {"caster_guid": c["guid"], "cast_id": f["cast_id"], "spell_id": f["spell_id"], "targets": [{"guid": c["guid"]}]}])
		replies.append([Opcodes.SMSG_AURA_UPDATE, {"unit_guid": c["guid"], "slot": 0, "spell_id": f["spell_id"], "caster_guid": c["guid"],
			"stacks": 1, "duration_ms": 10000, "remaining_ms": 10000, "flags": 2}])
	replies.append([Opcodes.SMSG_COOLDOWN, {"spell_id": f["spell_id"], "duration_ms": 0, "category_id": 0, "gcd_ms": 1500}])
	return replies


# --- Quests (16) and money (11) -------------------------------------------------

const QUEST_ID := 501
const QUEST_KILLS := 3


func _giver_status(npc_guid: int, conn: Dictionary) -> int:
	var npc := _npc(npc_guid)
	if not npc.get("quest_giver", false) or not conn.has("character"):
		return Opcodes.QuestGiverStatus.QUESTGIVER_NONE
	var q: Dictionary = conn["character"].get("quest", {})
	if q.is_empty():
		return Opcodes.QuestGiverStatus.QUESTGIVER_NONE if conn["character"].get("quest_done", false) else Opcodes.QuestGiverStatus.QUESTGIVER_AVAILABLE
	return Opcodes.QuestGiverStatus.QUESTGIVER_REWARD_READY if q["kills"] >= QUEST_KILLS else Opcodes.QuestGiverStatus.QUESTGIVER_INCOMPLETE


func _quest_hello(f: Dictionary, conn: Dictionary) -> Array:
	var status := _giver_status(f["npc_guid"], conn)
	var quests := [] if status == Opcodes.QuestGiverStatus.QUESTGIVER_NONE else [{"quest_id": QUEST_ID, "title": "Jabalíes en el camino", "status": status}]
	return [[Opcodes.SMSG_QUESTGIVER_QUEST_LIST, {"npc_guid": f["npc_guid"], "greeting": "La paz sea contigo, viajero.", "quests": quests}]]


func _quest_details(npc_guid: int) -> Dictionary:
	return {"npc_guid": npc_guid, "quest_id": QUEST_ID, "quest_level": 2, "title": "Jabalíes en el camino",
		"details": "Los jabalíes han vuelto a destrozar los sembrados de la abadía. Si no los ahuyentamos, este invierno pasaremos hambre.",
		"objectives_text": "Mata 3 jabalíes cerca del camino.",
		"objectives": [{"type": Opcodes.QuestObjectiveType.OBJECTIVE_KILL, "target": 1, "count": QUEST_KILLS, "text": "Jabalíes muertos"}],
		"reward_xp": 250, "reward_money": 150, "reward_items": [{"choice": 1, "item_id": 102, "count": 1}, {"choice": 1, "item_id": 103, "count": 5}],
		"reward_reputation": []}


func _quest_accept(f: Dictionary, conn: Dictionary) -> Array:
	var c: Dictionary = conn["character"]
	c["quest"] = {"kills": 0}
	return [[Opcodes.SMSG_QUEST_RESULT, {"quest_id": QUEST_ID, "result": Opcodes.QuestResult.QUEST_RESULT_ACCEPTED, "slot": 0}],
		[Opcodes.SMSG_QUEST_LOG, _quest_log(c)],
		[Opcodes.SMSG_QUESTGIVER_STATUS, {"npc_guid": f["npc_guid"], "status": _giver_status(f["npc_guid"], conn)}]] + extra.quest_areas(c)


func _quest_kill(c: Dictionary, npc: Dictionary) -> Array:
	var q: Dictionary = c.get("quest", {})
	if q.is_empty() or npc.get("template_id", 0) != 1 or q["kills"] >= QUEST_KILLS:
		return []
	q["kills"] += 1
	var replies := [[Opcodes.SMSG_QUESTUPDATE_PROGRESS, {"quest_id": QUEST_ID, "index": 0, "current": q["kills"], "required": QUEST_KILLS}],
		[Opcodes.SMSG_QUEST_LOG, _quest_log(c)]]
	if q["kills"] >= QUEST_KILLS:
		replies.append([Opcodes.SMSG_QUESTUPDATE_COMPLETE, {"quest_id": QUEST_ID}])
		for n in npcs:
			if n.get("quest_giver", false):
				replies.append([Opcodes.SMSG_QUESTGIVER_STATUS, {"npc_guid": n["guid"], "status": Opcodes.QuestGiverStatus.QUESTGIVER_REWARD_READY}])
	return replies


func _quest_reward(f: Dictionary, conn: Dictionary) -> Array:
	var c: Dictionary = conn["character"]
	if c.get("quest", {}).get("kills", 0) < QUEST_KILLS:
		return [[Opcodes.SMSG_QUEST_RESULT, {"quest_id": QUEST_ID, "result": Opcodes.QuestResult.QUEST_RESULT_NOT_COMPLETE, "slot": 0}]]
	c.erase("quest")
	c["quest_done"] = true
	var item_id: int = [102, 103][clampi(f["choice_index"], 0, 1)]
	var replies := [[Opcodes.SMSG_QUEST_REWARD, {"quest_id": QUEST_ID, "xp": 250, "money": 150, "items": [{"item_id": item_id, "count": 1}], "next_quest_id": 0}],
		_money(c, 150, Opcodes.MoneyReasonCode.MONEY_QUEST), [Opcodes.SMSG_QUEST_LOG, _quest_log(c)],
		[Opcodes.SMSG_QUESTGIVER_STATUS, {"npc_guid": f["npc_guid"], "status": Opcodes.QuestGiverStatus.QUESTGIVER_NONE}]]
	replies.append_array(_give_xp(c, 250, Opcodes.XpGainSource.XP_SOURCE_QUEST))
	return replies


func _quest_log(c: Dictionary) -> Dictionary:
	var entries := []
	var q: Dictionary = c.get("quest", {})
	if not q.is_empty():
		entries.append({"slot": 0, "quest_id": QUEST_ID, "title": "Jabalíes en el camino",
			"state": Opcodes.QuestState.QUEST_COMPLETE if q["kills"] >= QUEST_KILLS else Opcodes.QuestState.QUEST_INCOMPLETE,
			"seconds_left": 0, "progress0": q["kills"], "progress1": 0, "progress2": 0, "progress3": 0})
	return {"max_entries": 20, "entries": entries}


func _money(c: Dictionary, delta: int, reason: int) -> Array:
	c["money"] = maxi(0, c.get("money", 2500) + delta)
	return [Opcodes.SMSG_MONEY_UPDATE, {"money": c["money"], "delta": absi(delta), "delta_negative": int(delta < 0), "reason": reason}]


func _vendor(opcode: int, f: Dictionary, conn: Dictionary) -> Array:
	var c: Dictionary = conn["character"]
	var inv := _inventory_of(c)
	var action := Opcodes.VendorAction.VENDOR_ACTION_BUY if opcode == Opcodes.CMSG_BUY_ITEM else Opcodes.VendorAction.VENDOR_ACTION_SELL
	var done := func(res: int, money_delta: int) -> Array:
		var out := [[Opcodes.SMSG_VENDOR_RESULT, {"request_id": f["request_id"], "action": action, "result": res, "item_entry": f["item_entry"], "count": f["count"], "money": c.get("money", 2500)}]]
		if res == Opcodes.VendorResult.VENDOR_OK:
			out.append(_money(c, money_delta, Opcodes.MoneyReasonCode.MONEY_VENDOR_BUY if money_delta < 0 else Opcodes.MoneyReasonCode.MONEY_VENDOR_SELL))
		return out
	if opcode == Opcodes.CMSG_BUY_ITEM:
		var price: int = f["expected_total"]
		if c.get("money", 2500) < price:
			return done.call(Opcodes.VendorResult.VENDOR_NOT_ENOUGH_MONEY, 0)
		for slot in range(BACKPACK_START, BACKPACK_END + 1):
			if not inv.has(slot):
				next_item_guid += 1
				inv[slot] = {"slot": slot, "item_guid": next_item_guid, "entry": f["item_entry"], "count": f["count"], "durability": 0, "max_durability": 0}
				return done.call(Opcodes.VendorResult.VENDOR_OK, -price) + [[Opcodes.SMSG_INVENTORY_UPDATE, {"request_id": 0, "containers": [], "slots": [_wire(inv[slot], slot)]}]]
		return done.call(Opcodes.VendorResult.VENDOR_INV_FULL, 0)
	for slot in inv:
		if slot >= BACKPACK_START and inv[slot]["entry"] == f["item_entry"]:
			var price: int = ITEMS[f["item_entry"]]["sell_price"] * inv[slot]["count"]
			inv.erase(slot)
			return done.call(Opcodes.VendorResult.VENDOR_OK, price) + [[Opcodes.SMSG_INVENTORY_UPDATE, {"request_id": 0, "containers": [], "slots": [_wire({}, slot)]}]]
	return done.call(Opcodes.VendorResult.VENDOR_ITEM_NOT_FOUND, 0)
