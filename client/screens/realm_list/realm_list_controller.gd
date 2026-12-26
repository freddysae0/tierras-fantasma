class_name RealmListController
extends RefCounted
## Realm list logic (docs/arquitectura/cliente.md, "Lista de reinos";
## 01-cuentas-y-acceso.md, R20-R27):
## 1. GET /v1/realms on the authserver (HTTPS + JSON, with the session token).
## 2. Choosing one: POST /v1/realm-ticket -> one-use ticket (hex) + address.
## 3. Connect to that worldserver (ENet) and send CMSG_AUTH_SESSION with the
##    ticket as bytes.
## 4. AUTH_OK -> the session is in character selection.

signal realms_received(realms: Array)
signal status_changed(text_key: String, is_error: bool)
signal entered_realm(realm: Dictionary)
## The session token expired (401): back to the login screen.
signal session_expired

const TICKET_TEXT := {
	"TICKET_UNKNOWN_REALM": "REALM_UNKNOWN",
	"TICKET_REALM_OFFLINE": "REALM_OFFLINE",
	"TICKET_RATE_LIMITED": "REALM_RATE_LIMITED",
}
const AUTH_TEXT := {
	Opcodes.AuthResult.AUTH_INVALID_TICKET: "REALM_AUTH_INVALID_TICKET",
	Opcodes.AuthResult.AUTH_BANNED: "LOGIN_BANNED",
	Opcodes.AuthResult.AUTH_SUSPENDED: "LOGIN_SUSPENDED",
	Opcodes.AuthResult.AUTH_UNAVAILABLE: "REALM_AUTH_UNAVAILABLE",
	Opcodes.AuthResult.AUTH_VERSION_INVALID: "LOGIN_VERSION_INVALID",
	Opcodes.AuthResult.AUTH_SERVER_FULL: "REALM_FULL",
}

## What the server allows (01, Auth.TicketsPerMinute), with a second of margin.
const MAX_TICKETS := 3
const TICKETS_WINDOW_MSEC := 61000

var api: AuthApi
## Realms as the screen uses them: status and population as enum values.
var realms: Array = []
var busy := false
## Creates the worldserver connection when a ticket arrives (Game.open_world).
var open_world: Callable
var log_event: Callable = func(_event: String, _fields: Dictionary) -> void: pass

var _world: Transport
var _realm := {}
## Of our account in this realm, as the server says: 0 player, 1 or more staff (19).
var access_level := 0
var _ticket := PackedByteArray()
var _world_dispatcher := PacketDispatcher.new()


func _init(auth_api: AuthApi, world_opener: Callable) -> void:
	api = auth_api
	open_world = world_opener
	_world_dispatcher.register(Opcodes.SMSG_AUTH_RESPONSE, _on_auth_response)
	_world_dispatcher.register(Opcodes.SMSG_SESSION_CLOSED, _on_session_closed)


func refresh() -> void:
	var reply := await api.realms()
	if reply["status"] == 401:
		session_expired.emit()
		return
	if reply["status"] != 200:
		status_changed.emit("LOGIN_CONNECTION_FAILED", true)
		return
	realms = []
	for r in reply["body"].get("realms", []):
		realms.append({"id": int(r["id"]), "name": r["name"], "region": r.get("region", ""),
			"status": Opcodes.RealmStatus.get(r["status"], Opcodes.RealmStatus.REALM_OFFLINE),
			"population": Opcodes.RealmPopulation.get(r.get("population", ""), Opcodes.RealmPopulation.POPULATION_LOW),
			"characters": int(r.get("characters", 0))})
	realms_received.emit(realms)


func choose(realm: Dictionary) -> void:
	if busy:
		return
	busy = true
	_realm = realm
	status_changed.emit("REALM_CONNECTING", false)
	if not _can_ask_ticket():
		busy = false
		status_changed.emit("REALM_RATE_LIMITED", true)
		return
	var reply := await _ask_ticket(realm["id"])
	if reply["status"] == 0 and _can_ask_ticket():
		# No answer, or it came after our own time limit (a long stop of the
		# game): once more, as the server had probably answered.
		log_event.call("realm.ticket_retry", {"realm_id": realm["id"]})
		reply = await _ask_ticket(realm["id"])
	if reply["status"] == 401:
		busy = false
		session_expired.emit()
		return
	var result: String = reply["body"].get("result", "")
	if result != "TICKET_OK":
		busy = false
		status_changed.emit(TICKET_TEXT.get(result, "REALM_CONNECTION_FAILED"), true)
		return
	_ticket = String(reply["body"]["ticket"]).hex_decode()
	_world = open_world.call()
	_world_dispatcher.log_event = log_event
	_world.connected.connect(_on_world_connected)
	_world.disconnected.connect(_on_world_disconnected)
	_world.packet_received.connect(_world_dispatcher.dispatch)
	if _world.connect_to(reply["body"]["address"], int(reply["body"]["port"])) != OK:
		_fail("REALM_CONNECTION_FAILED")


func _can_ask_ticket() -> bool:
	var now := Time.get_ticks_msec()
	while not api.tickets_asked_at.is_empty() and now - api.tickets_asked_at[0] > TICKETS_WINDOW_MSEC:
		api.tickets_asked_at.pop_front()
	return api.tickets_asked_at.size() < MAX_TICKETS


func _ask_ticket(realm_id: int) -> Dictionary:
	api.tickets_asked_at.append(Time.get_ticks_msec())
	return await api.realm_ticket(realm_id)


func _on_world_connected() -> void:
	_world.send_fields(Opcodes.CMSG_AUTH_SESSION, {"ticket": _ticket, "client_version": Opcodes.PROTOCOL_VERSION})
	_ticket = PackedByteArray()  # one use: forget it


func _on_auth_response(fields: Dictionary) -> void:
	var ok: bool = fields["result"] == Opcodes.AuthResult.AUTH_OK
	log_event.call("realm.joined", {"realm_id": _realm.get("id", 0), "ok": ok, "result": Opcodes.AuthResult.find_key(fields["result"])})
	if not ok:
		_fail(AUTH_TEXT.get(fields["result"], "REALM_CONNECTION_FAILED"))
		return
	busy = false
	access_level = fields["access_level"]
	_world.disconnected.disconnect(_on_world_disconnected)
	entered_realm.emit(_realm)


func _on_session_closed(fields: Dictionary) -> void:
	_fail("SESSION_CLOSED_%s" % Opcodes.SessionCloseReason.find_key(fields["reason"]))


func _on_world_disconnected(reason: String) -> void:
	if reason != Transport.LOCAL_CLOSE and busy:
		_fail("REALM_CONNECTION_FAILED")


func _fail(text_key: String) -> void:
	busy = false
	_ticket = PackedByteArray()
	if _world != null and _world.is_open():
		_world.disconnected.disconnect(_on_world_disconnected)
		_world.close()
	status_changed.emit(text_key, true)
