class_name TransportEnet
extends Transport
## The real transport: Godot's low-level ENetConnection, encrypted with DTLS.
## One ENet packet = one protocol packet (header + payload).
##
## DTLS is required in production. [member tls_options] = null disables it,
## and is only meant for local tests (it is logged as a warning).

## Seconds to wait for the server to answer the connection.
const CONNECT_TIMEOUT := 5.0

var tls_options: TLSOptions
## Development only: connect without DTLS when the server is on this machine
## (the worldserver has no DTLS yet; the authserver also uses plain HTTP on
## loopback). Never for a remote address.
var allow_plain_loopback := false
## Name the server certificate must be issued for (DTLS).
var tls_hostname := ""
## Callback for log events: func(event: String, fields: Dictionary).
var log_event: Callable = func(_event: String, _fields: Dictionary) -> void: pass

var _host: ENetConnection
var _peer: ENetPacketPeer
var _open := false
var _connecting_since := -1.0


func _init(options: TLSOptions = null, hostname: String = "") -> void:
	tls_options = options
	tls_hostname = hostname


func connect_to(host: String, port: int) -> Error:
	close()
	_host = ENetConnection.new()
	var err := _host.create_host(1, CHANNEL_COUNT)
	if err != OK:
		return err
	var plain := tls_options == null or (allow_plain_loopback and is_loopback(host))
	if not plain:
		err = _host.dtls_client_setup(tls_hostname if tls_hostname != "" else host, tls_options)
		if err != OK:
			return err
	else:
		log_event.call("net.insecure_connection", {"host": host, "port": port})
	_peer = _host.connect_to_host(host, port, CHANNEL_COUNT)
	if _peer == null:
		return ERR_CANT_CONNECT
	_connecting_since = Time.get_ticks_msec() / 1000.0
	return OK


func send(opcode: int, payload: PackedByteArray, channel: int = CHANNEL_RELIABLE) -> void:
	if not _open:
		return
	# Reliable channel: reliable + ordered. Movement: unreliable but sequenced
	# (ENet drops late packets instead of delivering them out of order).
	var flags := ENetPacketPeer.FLAG_RELIABLE if channel == CHANNEL_RELIABLE else 0
	_peer.send(channel, PacketCodec.encode(opcode, payload), flags)
	packets_sent += 1


func poll() -> void:
	if _host == null:
		return
	if not _open and _connecting_since >= 0.0:
		if Time.get_ticks_msec() / 1000.0 - _connecting_since > CONNECT_TIMEOUT:
			_drop("timeout")
			return
	while _host != null:
		var event := _host.service(0)
		var type: int = event[0]
		if type == ENetConnection.EVENT_NONE:
			break
		if type == ENetConnection.EVENT_ERROR:
			_drop("error")
			break
		match type:
			ENetConnection.EVENT_CONNECT:
				_open = true
				_connecting_since = -1.0
				connected.emit()
			ENetConnection.EVENT_DISCONNECT:
				_drop("server_closed" if _open else "refused")
			ENetConnection.EVENT_RECEIVE:
				_receive(event[1])


func close() -> void:
	if _peer != null and _open:
		_peer.peer_disconnect_now()
	var was_open := _open
	_reset()
	if was_open:
		disconnected.emit(LOCAL_CLOSE)


func is_open() -> bool:
	return _open


static func is_loopback(host: String) -> bool:
	return host == "127.0.0.1" or host == "localhost" or host == "::1"


func _receive(peer: ENetPacketPeer) -> void:
	var bytes := peer.get_packet()
	var packet := PacketCodec.decode(bytes)
	if packet.has("error"):
		# The server never sends broken packets: close instead of guessing.
		log_event.call("net.protocol_error", {"error": packet["error"], "size": bytes.size()})
		if _peer != null:
			_peer.peer_disconnect_now()
		_drop("protocol_error")
		return
	packets_received += 1
	packet_received.emit(packet["opcode"], packet["payload"])


func _drop(reason: String) -> void:
	_reset()
	disconnected.emit(reason)


func _reset() -> void:
	_open = false
	_connecting_since = -1.0
	_peer = null
	if _host != null:
		_host.destroy()
		_host = null
