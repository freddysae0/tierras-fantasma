class_name LoginController
extends RefCounted
## Logic of the login screen, apart from its nodes so it can be tested with
## the simulated server. The screen shows what this class reports.
##
## Flow (docs/arquitectura/cliente.md, "Login"): check the fields, connect,
## send CMSG_AUTH_LOGON with the protocol version, wait for
## SMSG_AUTH_LOGON_RESULT and turn it into a message for the player.
## The password is never kept: it only lives in the packet being sent.

enum Step { IDLE, CONNECTING, WAITING, DONE }

## [param text_key]: key of i18n/es.json. [param is_error]: show it in red.
signal status_changed(text_key: String, is_error: bool)
signal logged_in

## Message for each LogonResult.
const RESULT_TEXT := {
	Opcodes.LogonResult.LOGON_OK: "LOGIN_OK",
	Opcodes.LogonResult.LOGON_INVALID_CREDENTIALS: "LOGIN_INVALID_CREDENTIALS",
	Opcodes.LogonResult.LOGON_BANNED: "LOGIN_BANNED",
	Opcodes.LogonResult.LOGON_SUSPENDED: "LOGIN_SUSPENDED",
	Opcodes.LogonResult.LOGON_RATE_LIMITED: "LOGIN_RATE_LIMITED",
	Opcodes.LogonResult.LOGON_VERSION_INVALID: "LOGIN_VERSION_INVALID",
	Opcodes.LogonResult.LOGON_SERVER_BUSY: "LOGIN_SERVER_BUSY",
}

var step := Step.IDLE
var transport: Transport
var host: String
var port: int
## Callback for log events: func(event: String, fields: Dictionary).
var log_event: Callable = func(_event: String, _fields: Dictionary) -> void: pass

var _dispatcher := PacketDispatcher.new()
var _pending_logon := PackedByteArray()  # the encoded CMSG_AUTH_LOGON until it is sent


func _init(connection: Transport, server_host: String, server_port: int) -> void:
	transport = connection
	host = server_host
	port = server_port
	_dispatcher.register(Opcodes.SMSG_AUTH_LOGON_RESULT, _on_logon_result)
	transport.connected.connect(_on_connected)
	transport.disconnected.connect(_on_disconnected)
	transport.packet_received.connect(_on_packet)


func submit(account: String, password: String) -> void:
	if step == Step.CONNECTING or step == Step.WAITING:
		return
	if account.strip_edges().is_empty() or password.is_empty():
		status_changed.emit("LOGIN_EMPTY_FIELDS", true)
		return
	_dispatcher.log_event = log_event
	_pending_logon = PacketCodec.write_fields(Opcodes.CMSG_AUTH_LOGON, {
		"username": account.strip_edges(),
		"password": password,
		"client_version": Opcodes.PROTOCOL_VERSION,
		"locale": TranslationServer.get_locale(),
	})
	step = Step.CONNECTING
	status_changed.emit("LOGIN_CONNECTING", false)
	if transport.is_open():
		_on_connected()
	elif transport.connect_to(host, port) != OK:
		_fail("LOGIN_CONNECTION_FAILED", "connect_error")


func cancel() -> void:
	if step == Step.CONNECTING or step == Step.WAITING:
		_pending_logon = PackedByteArray()
		step = Step.IDLE
		transport.close()
		status_changed.emit("", false)


func _on_connected() -> void:
	if step != Step.CONNECTING:
		return
	transport.send(Opcodes.CMSG_AUTH_LOGON, _pending_logon)
	_pending_logon = PackedByteArray()  # forget the password as soon as it is sent
	step = Step.WAITING


func _on_packet(opcode: int, payload: PackedByteArray) -> void:
	_dispatcher.dispatch(opcode, payload)


func _on_logon_result(fields: Dictionary) -> void:
	if step != Step.WAITING:
		return
	var result: int = fields["result"]
	var ok := result == Opcodes.LogonResult.LOGON_OK
	log_event.call("auth.login_result", {
		"ok": ok,
		"result": Opcodes.LogonResult.find_key(result),
		"wait_seconds": fields["wait_seconds"],
	})
	if ok:
		step = Step.DONE
		status_changed.emit(RESULT_TEXT[result], false)
		logged_in.emit()
	else:
		step = Step.IDLE
		transport.close()
		status_changed.emit(RESULT_TEXT.get(result, "LOGIN_CONNECTION_FAILED"), true)


func _on_disconnected(reason: String) -> void:
	if reason == Transport.LOCAL_CLOSE:
		step = Step.IDLE  # we closed it ourselves (cancel, failure, quitting)
		return
	match step:
		Step.CONNECTING:
			_fail("LOGIN_CONNECTION_FAILED", reason)
		Step.WAITING, Step.DONE:
			_fail("LOGIN_DISCONNECTED", reason)


func _fail(text_key: String, reason: String) -> void:
	_pending_logon = PackedByteArray()
	step = Step.IDLE
	log_event.call("auth.login_result", {"ok": false, "result": "CONNECTION", "reason": reason})
	status_changed.emit(text_key, true)
