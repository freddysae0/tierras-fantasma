class_name TransportEnet
extends Transport
## The real transport: Godot's low-level ENetConnection.
## One ENet packet = one protocol packet (header + payload).
##
## Another thread (Link) attends the connection: ENet only answers the server
## while somebody calls it, and the server gives up on us after 5 s without
## answers. Opening the world on a busy computer stopped the main thread for
## longer than that, and the game stayed in "Cargando el mundo…" for ever.
## The main thread only leaves packets to send and, in poll(), takes the ones
## that have arrived.
##
## No DTLS: the server's ENet does not speak Godot's DTLS. Encryption goes
## inside the protocol (system 23: CMSG_ENCRYPTION_START / SMSG_ENCRYPTION_READY,
## test vectors in shared/protocol/crypto_vectors.json). It is off by default on
## the server (World.EncryptPackets = 0) and not implemented in the client yet.

## Seconds to wait for the server to answer the connection.
const CONNECT_TIMEOUT := 5.0
## Seconds without a single datagram from the server (its ENet answers our
## pings twice a second) to call the connection lost. ENet's own limit is not
## enough: depending on the delays it has measured, it takes up to 50 s.
const MAX_SILENCE := 8.0

## Callback for log events: func(event: String, fields: Dictionary).
var log_event: Callable = func(_event: String, _fields: Dictionary) -> void: pass
## A time between two poll() as long as this is logged: the game was stopped
## (the server would have thrown us out), not the connection.
var stall_log_msec := 5000

var _link: Link
var _thread: Thread
var _open := false
var _last_poll_msec := 0


func connect_to(host: String, port: int) -> Error:
	close()
	var link := Link.new()
	var err := link.connect_to(host, port)
	if err != OK:
		return err
	if not is_loopback(host):
		# Until system 23 is done, packets to a remote server travel unencrypted.
		log_event.call("net.unencrypted_connection", {"host": host, "port": port})
	_link = link
	_last_poll_msec = Time.get_ticks_msec()
	_thread = Thread.new()
	return _thread.start(link.run)


func send(opcode: int, payload: PackedByteArray, channel: int = CHANNEL_RELIABLE) -> void:
	if not _open:
		return
	# Reliable channel: reliable + ordered. Movement: unreliable but sequenced
	# (ENet drops late packets instead of delivering them out of order).
	var flags := ENetPacketPeer.FLAG_RELIABLE if channel == CHANNEL_RELIABLE else 0
	_link.send(channel, PacketCodec.encode(opcode, payload), flags)
	packets_sent += 1


func poll() -> void:
	if _link == null:
		return
	var link := _link
	var events := link.take_events()
	var now := Time.get_ticks_msec()
	if now - _last_poll_msec >= stall_log_msec:
		log_event.call("net.main_thread_stalled", {"ms": now - _last_poll_msec, "events_waiting": events.size()})
	_last_poll_msec = now
	for event in events:
		if _link != link:
			return  # closed by whoever received the previous one
		match event[0]:
			Link.CONNECTED:
				_open = true
				connected.emit()
			Link.RECEIVED:
				_receive(event[1])
			Link.LOST:
				if event[1] == "no_answer":
					log_event.call("net.connection_lost", {"silent_ms": event[2]})
				_drop(event[1])


func close() -> void:
	var was_open := _open
	_reset()
	if was_open:
		disconnected.emit(LOCAL_CLOSE)


func is_open() -> bool:
	return _open


static func is_loopback(host: String) -> bool:
	return host == "127.0.0.1" or host == "localhost" or host == "::1"


func _receive(bytes: PackedByteArray) -> void:
	var packet := PacketCodec.decode(bytes)
	if packet.has("error"):
		# The server never sends broken packets: close instead of guessing.
		log_event.call("net.protocol_error", {"error": packet["error"], "size": bytes.size()})
		_drop("protocol_error")
		return
	packets_received += 1
	packet_received.emit(packet["opcode"], packet["payload"])


func _drop(reason: String) -> void:
	_reset()
	disconnected.emit(reason)


func _reset() -> void:
	_open = false
	if _link != null:
		_link.stop()
		_thread.wait_to_finish()  # a few milliseconds: it says goodbye and ends
		_link = null
		_thread = null


func _notification(what: int) -> void:
	if what == NOTIFICATION_PREDELETE and _link != null:
		_link.stop()
		_thread.wait_to_finish()


## The connection itself. After connect_to(), only run() (in its thread)
## touches ENet; the rest goes through the two lists.
class Link extends RefCounted:
	enum { CONNECTED, RECEIVED, LOST }
	## How long it waits for the server before looking for something to send.
	const WAIT_MSEC := 2
	## The whole computer may stop, and this thread with it: that time does not
	## count as silence of the server.
	const MAX_STEP_MSEC := 250

	var _host := ENetConnection.new()
	var _peer: ENetPacketPeer
	var _mutex := Mutex.new()
	var _outgoing: Array = []  # [channel, bytes, flags]
	var _events: Array = []  # [CONNECTED], [RECEIVED, bytes] or [LOST, reason, silent msec]
	var _stopping := false

	func connect_to(host: String, port: int) -> Error:
		var err := _host.create_host(1, CHANNEL_COUNT)
		if err != OK:
			return err
		_peer = _host.connect_to_host(host, port, CHANNEL_COUNT)
		return OK if _peer != null else ERR_CANT_CONNECT

	func send(channel: int, bytes: PackedByteArray, flags: int) -> void:
		_mutex.lock()
		_outgoing.append([channel, bytes, flags])
		_mutex.unlock()

	func take_events() -> Array:
		_mutex.lock()
		var events := _events
		_events = []
		_mutex.unlock()
		return events

	func stop() -> void:
		_mutex.lock()
		_stopping = true
		_mutex.unlock()

	func run() -> void:
		var is_connected := false
		var silent := 0
		var before := Time.get_ticks_msec()
		var lost := ""
		while lost == "":
			_mutex.lock()
			var stopping := _stopping
			var outgoing := _outgoing
			_outgoing = []
			_mutex.unlock()
			if stopping:
				break
			for p in outgoing:
				_peer.send(p[0], p[1], p[2])
			var event := _host.service(WAIT_MSEC)
			while event[0] > ENetConnection.EVENT_NONE:
				if event[0] == ENetConnection.EVENT_CONNECT:
					is_connected = true
					_add([CONNECTED])
				elif event[0] == ENetConnection.EVENT_RECEIVE:
					_add([RECEIVED, event[1].get_packet()])
				else:
					break
				event = _host.service(0)
			var now := Time.get_ticks_msec()
			silent += mini(now - before, MAX_STEP_MSEC)
			before = now
			if _host.pop_statistic(ENetConnection.HOST_TOTAL_RECEIVED_PACKETS) > 0:
				silent = 0
			if event[0] == ENetConnection.EVENT_ERROR:
				lost = "error"
			elif event[0] == ENetConnection.EVENT_DISCONNECT:
				# ENet says the same when the server closes and when it stops answering.
				lost = "refused" if not is_connected else ("server_closed" if silent == 0 else "no_answer")
			elif not is_connected and silent >= CONNECT_TIMEOUT * 1000:
				lost = "timeout"
			elif is_connected and silent >= MAX_SILENCE * 1000:
				lost = "no_answer"
		if lost != "":
			_add([LOST, lost, silent])
		if _peer.is_active():
			_peer.peer_disconnect_now()
		_host.destroy()

	func _add(event: Array) -> void:
		_mutex.lock()
		_events.append(event)
		_mutex.unlock()
