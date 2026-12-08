extends GutTest
## S6b: the real transport. A local ENet host with DTLS (self-signed
## certificate made for the test) plays the server.

const PORT := 47400

var server: ENetConnection
var server_peer: ENetPacketPeer
var server_received: Array = []
var client: TransportEnet
var client_received: Array = []
var client_disconnects: Array = []
var cert: X509Certificate
var key: CryptoKey


func before_all() -> void:
	var crypto := Crypto.new()
	key = crypto.generate_rsa(2048)
	cert = crypto.generate_self_signed_certificate(key, "CN=localhost,O=Tierras Fantasma,C=ES")


func before_each() -> void:
	server_received = []
	client_received = []
	client_disconnects = []
	server_peer = null
	server = ENetConnection.new()
	assert_eq(server.create_host_bound("127.0.0.1", PORT, 4, Transport.CHANNEL_COUNT), OK)
	assert_eq(server.dtls_server_setup(TLSOptions.server(key, cert)), OK)
	client = TransportEnet.new(TLSOptions.client(cert), "localhost")
	client.packet_received.connect(func(op: int, payload: PackedByteArray) -> void: client_received.append([op, payload]))
	client.disconnected.connect(func(reason: String) -> void: client_disconnects.append(reason))


func after_each() -> void:
	client.close()
	server.destroy()


func test_connects_over_dtls_and_exchanges_packets_on_both_channels() -> void:
	watch_signals(client)
	assert_eq(client.connect_to("127.0.0.1", PORT), OK)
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
	client.connect_to("127.0.0.1", PORT)
	_pump_until(func() -> bool: return client.is_open() and server_peer != null)
	server_peer.send(Transport.CHANNEL_RELIABLE, PackedByteArray([1, 0, 9, 0]), ENetPacketPeer.FLAG_RELIABLE)
	_pump_until(func() -> bool: return not client_disconnects.is_empty())
	assert_eq(client_disconnects, ["protocol_error"])
	assert_false(client.is_open())


func test_server_disconnect_is_reported() -> void:
	client.connect_to("127.0.0.1", PORT)
	_pump_until(func() -> bool: return client.is_open() and server_peer != null)
	server_peer.peer_disconnect()
	_pump_until(func() -> bool: return not client_disconnects.is_empty())
	assert_eq(client_disconnects, ["server_closed"])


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
