extends Transport
## In-process transport that talks to dev/mock_server.gd. Packets still go
## through PacketCodec in both directions, so the mock also exercises the
## real encoding. Never exported (export_presets.cfg excludes res://dev/).

const MockServer := preload("res://dev/mock_server.gd")

var server: RefCounted
## State of this connection on the simulated server (account, session state…).
var conn := {}
var _open := false
var _pending_connect := false
var _pending_disconnect := ""
var _inbox: Array[PackedByteArray] = []


## Several transports can share one [param shared_server] (auth and world).
func _init(shared_server: RefCounted = null) -> void:
	server = shared_server if shared_server != null else MockServer.new()


func connect_to(_host: String, _port: int) -> Error:
	conn = {"state": Opcodes.STATE_UNAUTHENTICATED}
	_pending_connect = true
	return OK


func send(opcode: int, payload: PackedByteArray, _channel: int = CHANNEL_RELIABLE) -> void:
	if not _open:
		return
	packets_sent += 1
	var packet := PacketCodec.decode(PacketCodec.encode(opcode, payload))
	var fields: Variant = PacketCodec.read_fields(packet["opcode"], packet["payload"])
	if fields == null:
		return  # a real server would close the connection; the tests check this path elsewhere
	for reply in server.handle(packet["opcode"], fields, conn):
		_inbox.append(PacketCodec.encode(reply[0], PacketCodec.write_fields(reply[0], reply[1])))


## Simulates the server closing the connection (for tests).
func server_disconnect(reason: String) -> void:
	_pending_disconnect = reason


func poll() -> void:
	if _pending_connect:
		_pending_connect = false
		_open = true
		connected.emit()
	if _open and server.has_method("update"):
		for reply in server.update(conn, Time.get_ticks_msec()):
			_inbox.append(PacketCodec.encode(reply[0], PacketCodec.write_fields(reply[0], reply[1])))
	while _open and not _inbox.is_empty():
		var packet := PacketCodec.decode(_inbox.pop_front())
		packets_received += 1
		packet_received.emit(packet["opcode"], packet["payload"])
	if _pending_disconnect != "" and _open:
		_open = false
		var reason := _pending_disconnect
		_pending_disconnect = ""
		disconnected.emit(reason)


func close() -> void:
	if _open:
		_open = false
		_inbox.clear()
		disconnected.emit(LOCAL_CLOSE)


func is_open() -> bool:
	return _open
