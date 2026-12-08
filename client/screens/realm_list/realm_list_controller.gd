class_name RealmListController
extends RefCounted
## Realm list logic (docs/arquitectura/cliente.md, "Lista de reinos";
## 01-cuentas-y-acceso.md, R20-R27):
## 1. CMSG_REALM_LIST on the authserver connection -> list of realms.
## 2. Choosing one: CMSG_REALM_TICKET_REQUEST -> one-use ticket + address.
## 3. Connect to that worldserver and send CMSG_AUTH_SESSION with the ticket.
## 4. AUTH_OK -> the session is in character selection.

signal realms_received(realms: Array)
signal status_changed(text_key: String, is_error: bool)
signal entered_realm(realm: Dictionary)

const TICKET_TEXT := {
	Opcodes.TicketResult.TICKET_UNKNOWN_REALM: "REALM_UNKNOWN",
	Opcodes.TicketResult.TICKET_REALM_OFFLINE: "REALM_OFFLINE",
	Opcodes.TicketResult.TICKET_RATE_LIMITED: "REALM_RATE_LIMITED",
}
const AUTH_TEXT := {
	Opcodes.AuthResult.AUTH_INVALID_TICKET: "REALM_AUTH_INVALID_TICKET",
	Opcodes.AuthResult.AUTH_BANNED: "LOGIN_BANNED",
	Opcodes.AuthResult.AUTH_SUSPENDED: "LOGIN_SUSPENDED",
	Opcodes.AuthResult.AUTH_UNAVAILABLE: "REALM_AUTH_UNAVAILABLE",
	Opcodes.AuthResult.AUTH_VERSION_INVALID: "LOGIN_VERSION_INVALID",
	Opcodes.AuthResult.AUTH_SERVER_FULL: "REALM_FULL",
}

var auth: Transport
var realms: Array = []
var busy := false
## Creates the worldserver connection when a ticket arrives (Game.open_world).
var open_world: Callable
var log_event: Callable = func(_event: String, _fields: Dictionary) -> void: pass

var _world: Transport
var _realm := {}
var _ticket := PackedByteArray()
var _auth_dispatcher := PacketDispatcher.new()
var _world_dispatcher := PacketDispatcher.new()


func _init(auth_connection: Transport, world_opener: Callable) -> void:
	auth = auth_connection
	open_world = world_opener
	_auth_dispatcher.state = Opcodes.STATE_AUTHENTICATED  # logged in on the authserver
	_auth_dispatcher.register(Opcodes.SMSG_REALM_LIST, _on_realm_list)
	_auth_dispatcher.register(Opcodes.SMSG_REALM_TICKET, _on_ticket)
	auth.packet_received.connect(_auth_dispatcher.dispatch)
	_world_dispatcher.register(Opcodes.SMSG_AUTH_RESPONSE, _on_auth_response)
	_world_dispatcher.register(Opcodes.SMSG_SESSION_CLOSED, _on_session_closed)


func refresh() -> void:
	_auth_dispatcher.log_event = log_event
	auth.send_fields(Opcodes.CMSG_REALM_LIST, {})


func choose(realm: Dictionary) -> void:
	if busy:
		return
	busy = true
	_realm = realm
	status_changed.emit("REALM_CONNECTING", false)
	auth.send_fields(Opcodes.CMSG_REALM_TICKET_REQUEST, {"realm_id": realm["id"]})


func _on_realm_list(fields: Dictionary) -> void:
	realms = fields["realms"]
	realms_received.emit(realms)


func _on_ticket(fields: Dictionary) -> void:
	if fields["result"] != Opcodes.TicketResult.TICKET_OK:
		busy = false
		status_changed.emit(TICKET_TEXT.get(fields["result"], "REALM_UNKNOWN"), true)
		return
	_ticket = fields["ticket"]
	_world = open_world.call()
	_world_dispatcher.log_event = log_event
	_world.connected.connect(_on_world_connected)
	_world.disconnected.connect(_on_world_disconnected)
	_world.packet_received.connect(_world_dispatcher.dispatch)
	if _world.connect_to(fields["address"], fields["port"]) != OK:
		_fail("REALM_CONNECTION_FAILED")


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
