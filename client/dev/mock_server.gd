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

const MAX_FAILED_LOGONS := 5
const RATE_LIMIT_SECONDS := 300
const MAX_CHARACTERS := 10
const DELETE_KEEP_LEVEL := 5  # level 5+ goes to "deleted" for 30 days (R19)
const RESTORE_DAYS := 30
const WORLD_PORT := 7410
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


func _init() -> void:
	# "prueba" starts with two characters so the selection screen has something to show.
	_add_character("prueba", "Peña", 1, 1, 12)
	_add_character("prueba", "Gorza", 5, 6, 3)


## Handles one packet from a connection and returns the replies as
## an Array of [opcode, fields: Dictionary].
func handle(opcode: int, fields: Dictionary, conn: Dictionary) -> Array:
	if overrides.has(opcode):
		return overrides[opcode].call(fields, conn)
	match opcode:
		Opcodes.CMSG_PING:
			return [[Opcodes.SMSG_PONG, {"sequence": fields["sequence"]}]]
		Opcodes.CMSG_AUTH_LOGON:
			return [[Opcodes.SMSG_AUTH_LOGON_RESULT, _logon(fields, conn)]]
		Opcodes.CMSG_REALM_LIST:
			return [[Opcodes.SMSG_REALM_LIST, {"realms": _realm_list(conn)}]]
		Opcodes.CMSG_REALM_TICKET_REQUEST:
			return [[Opcodes.SMSG_REALM_TICKET, _ticket(fields, conn)]]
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
		Opcodes.CMSG_LOGOUT_REQUEST:
			conn["guid"] = 0
			conn["state"] = Opcodes.STATE_AUTHENTICATED
			return [[Opcodes.SMSG_LOGOUT_RESPONSE, {"result": Opcodes.LogoutResult.LOGOUT_OK, "instant": 1, "wait_seconds": 0}],
				[Opcodes.SMSG_LOGOUT_COMPLETE, {}]]
	return []


func _logon(fields: Dictionary, conn: Dictionary) -> Dictionary:
	var reply := {"result": Opcodes.LogonResult.LOGON_OK, "wait_seconds": 0,
		"suspended_until": 0, "reason": "", "deletion_cancelled": 0}
	var account: String = fields["username"].to_lower()
	if fields["client_version"] != Opcodes.PROTOCOL_VERSION:
		reply["result"] = Opcodes.LogonResult.LOGON_VERSION_INVALID
	elif failed_logons >= MAX_FAILED_LOGONS:
		reply["result"] = Opcodes.LogonResult.LOGON_RATE_LIMITED
		reply["wait_seconds"] = RATE_LIMIT_SECONDS
	elif accounts.get(account, null) != fields["password"]:
		failed_logons += 1
		reply["result"] = Opcodes.LogonResult.LOGON_INVALID_CREDENTIALS
	elif account == "suspendida":
		reply["result"] = Opcodes.LogonResult.LOGON_SUSPENDED
		reply["suspended_until"] = int(Time.get_unix_time_from_system()) + 3 * 24 * 3600
		reply["reason"] = "Cuenta de prueba suspendida"
	elif account == "bloqueada":
		reply["result"] = Opcodes.LogonResult.LOGON_BANNED
	else:
		failed_logons = 0
		conn["account"] = account
		conn["state"] = Opcodes.STATE_AUTHENTICATED
	return reply


func _realm_list(conn: Dictionary) -> Array:
	var result := []
	for realm in realms:
		var entry: Dictionary = realm.duplicate()
		entry["characters"] = _active(conn.get("account", "")).size() if realm["id"] == 1 else 0
		result.append(entry)
	return result


func _ticket(fields: Dictionary, conn: Dictionary) -> Dictionary:
	var reply := {"result": Opcodes.TicketResult.TICKET_OK, "ticket": PackedByteArray(), "address": "", "port": 0}
	var realm: Variant = null
	for r in realms:
		if r["id"] == fields["realm_id"]:
			realm = r
	if realm == null:
		reply["result"] = Opcodes.TicketResult.TICKET_UNKNOWN_REALM
	elif realm["status"] == Opcodes.RealmStatus.REALM_OFFLINE:
		reply["result"] = Opcodes.TicketResult.TICKET_REALM_OFFLINE
	else:
		var ticket := Crypto.new().generate_random_bytes(32)
		tickets[ticket.hex_encode()] = {"account": conn["account"], "realm_id": realm["id"]}
		reply["ticket"] = ticket
		reply["address"] = "127.0.0.1"
		reply["port"] = WORLD_PORT
	return reply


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
		c["purge_at"] = int(Time.get_unix_time_from_system()) + RESTORE_DAYS * 24 * 3600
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
	var replies := [[Opcodes.SMSG_LOGIN_VERIFY_WORLD, {"map_id": c["map_id"], "x": c["x"], "y": c["y"], "facing": c["facing"]}]]
	if c["first_login"]:
		c["first_login"] = false
		replies.append([Opcodes.SMSG_FIRST_LOGIN_INTRO, {"race_id": c["race_id"], "intro_text_id": c["race_id"]}])
	return replies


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
