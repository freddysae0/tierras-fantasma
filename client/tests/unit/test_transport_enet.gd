extends GutTest
## S6b: the real transport. A local ENet host plays the server (no DTLS:
## encryption goes inside the protocol, system 23).

var port := 0  # a free one each time: several suites may run at once
var server: ENetConnection
var server_peer: ENetPacketPeer
var server_received: Array = []
var client: TransportEnet
var client_received: Array = []
var client_disconnects: Array = []
func before_each() -> void:
	server_received = []
	client_received = []
	client_disconnects = []
	server_peer = null
	server = ENetConnection.new()
	assert_eq(server.create_host_bound("127.0.0.1", 0, 4, Transport.CHANNEL_COUNT), OK)
	port = server.get_local_port()
	client = TransportEnet.new()
	client.packet_received.connect(func(op: int, payload: PackedByteArray) -> void: client_received.append([op, payload]))
	client.disconnected.connect(func(reason: String) -> void: client_disconnects.append(reason))


func after_each() -> void:
	client.close()
	server.destroy()


func test_connects_and_exchanges_packets_on_both_channels() -> void:
	watch_signals(client)
	assert_eq(client.connect_to("127.0.0.1", port), OK)
	_pump_until(func() -> bool: return client.is_open() and server_peer != null)
	assert_signal_emitted(client, "connected")

	client.send_fields(Opcodes.CMSG_PING, {"sequence": 1})
	client.send_fields(Opcodes.CMSG_PING, {"sequence": 2}, Transport.CHANNEL_MOVEMENT)
	_pump_until(func() -> bool: return server_received.size() == 2)
	assert_eq(server_received.size(), 2)
	var channels := server_received.map(func(r: Array) -> int: return r[0])
	channels.sort()
	assert_eq(channels, [Transport.CHANNEL_RELIABLE, Transport.CHANNEL_MOVEMENT])

	var pong := PacketCodec.encode(Opcodes.SMSG_PONG, PacketCodec.write_fields(Opcodes.SMSG_PONG, {"sequence": 1}))
	server_peer.send(Transport.CHANNEL_RELIABLE, pong, ENetPacketPeer.FLAG_RELIABLE)
	_pump_until(func() -> bool: return client_received.size() == 1)
	assert_eq(client_received[0][0], Opcodes.SMSG_PONG)


func test_broken_packet_from_the_server_closes_with_protocol_error() -> void:
	client.connect_to("127.0.0.1", port)
	_pump_until(func() -> bool: return client.is_open() and server_peer != null)
	server_peer.send(Transport.CHANNEL_RELIABLE, PackedByteArray([1, 0, 9, 0]), ENetPacketPeer.FLAG_RELIABLE)
	_pump_until(func() -> bool: return not client_disconnects.is_empty())
	assert_eq(client_disconnects, ["protocol_error"])
	assert_false(client.is_open())


func test_server_disconnect_is_reported() -> void:
	client.connect_to("127.0.0.1", port)
	_pump_until(func() -> bool: return client.is_open() and server_peer != null)
	server_peer.peer_disconnect()
	_pump_until(func() -> bool: return not client_disconnects.is_empty())
	assert_eq(client_disconnects, ["server_closed"])


## S39: our main thread stops (a screen loading from a busy disk) for longer
## than a server waits for an answer (ENet: 5 s; here 1 s, to be quick).
func test_a_stopped_game_keeps_its_connection() -> void:
	_connect_both()
	server_peer.set_timeout(1, 1000, 1000)
	var alive := [true]
	var stop := [false]
	var thread := Thread.new()
	thread.start(func() -> void:
		while not stop[0]:
			if server.service(5)[0] == ENetConnection.EVENT_DISCONNECT:
				alive[0] = false)
	OS.delay_msec(3000)  # the game does nothing at all
	stop[0] = true
	thread.wait_to_finish()
	assert_true(alive[0], "the server has not given us up")
	client.poll()
	assert_true(client.is_open())
	client.send_fields(Opcodes.CMSG_PING, {"sequence": 7})
	_pump_until(func() -> bool: return server_received.size() == 1)


## What arrives during the stop is delivered afterwards, in order.
func test_packets_that_arrive_during_a_stop_are_kept_in_order() -> void:
	_connect_both()
	for i in 200:
		server_peer.send(Transport.CHANNEL_RELIABLE, PacketCodec.encode(Opcodes.SMSG_PONG,
			PacketCodec.write_fields(Opcodes.SMSG_PONG, {"sequence": i})), ENetPacketPeer.FLAG_RELIABLE)
	for i in 50:
		server.service(10)
	assert_eq(client_received.size(), 0, "nothing reaches the game outside poll()")
	_pump_until(func() -> bool: return client_received.size() == 200)
	for i in 200:
		assert_eq(PacketCodec.read_fields(Opcodes.SMSG_PONG, client_received[i][1])["sequence"], i)


## S39: the server goes away without a word. The worst case for ENet alone:
## a stop of ours with something unanswered made it wait up to 50 s.
func test_a_dead_connection_is_noticed_within_ten_seconds() -> void:
	_connect_both()
	client.send_fields(Opcodes.CMSG_PING, {"sequence": 1})
	client.poll()
	var until := Time.get_ticks_msec() + 2000
	while Time.get_ticks_msec() < until:
		server.service(10)  # it answers, but our game is stopped
	for i in 10:
		server.service(10)
		client.poll()
	# From here on nobody attends the server's socket.
	client.send_fields(Opcodes.CMSG_PING, {"sequence": 2})
	var since := Time.get_ticks_msec()
	while client_disconnects.is_empty() and Time.get_ticks_msec() - since < 12000:
		client.poll()
		OS.delay_msec(10)
	var took := Time.get_ticks_msec() - since
	assert_eq(client_disconnects, ["no_answer"])
	assert_between(took, 4000, 10000)
	assert_false(client.is_open())


## A quiet but living server is not a dead one: ENet's own pings count.
func test_a_quiet_server_is_not_a_lost_connection() -> void:
	_connect_both()
	var since := Time.get_ticks_msec()
	while Time.get_ticks_msec() - since < 11000:
		server.service(10)
		client.poll()
	assert_true(client.is_open())
	assert_eq(client_disconnects, [])


## The log has to tell a stopped game from a dead connection.
func test_the_log_tells_a_stop_from_a_dead_connection() -> void:
	var events := {}
	client.log_event = func(event: String, fields: Dictionary) -> void: events[event] = fields
	_connect_both()
	client.stall_log_msec = 300
	OS.delay_msec(500)
	client.poll()
	assert_true(events.has("net.main_thread_stalled"))
	assert_between(int(events.get("net.main_thread_stalled", {}).get("ms", 0)), 500, 1500)
	assert_false(events.has("net.connection_lost"))


func test_closing_tells_the_server_at_once() -> void:
	_connect_both()
	client.close()
	assert_eq(client_disconnects, [Transport.LOCAL_CLOSE])
	var gone := false
	for i in 100:
		gone = gone or server.service(10)[0] == ENetConnection.EVENT_DISCONNECT
	assert_true(gone)


func _connect_both() -> void:
	client.connect_to("127.0.0.1", port)
	_pump_until(func() -> bool: return client.is_open() and server_peer != null)


## Runs both ends until [param done] is true (or about 5 seconds pass).
func _pump_until(done: Callable) -> void:
	for i in 500:
		var event := server.service(10)
		match event[0]:
			ENetConnection.EVENT_CONNECT:
				server_peer = event[1]
			ENetConnection.EVENT_RECEIVE:
				server_received.append([event[3], event[1].get_packet()])
		client.poll()
		if done.call():
			return
	fail_test("timed out")
