extends GutTest
## S6: the simulated transport and server (dev/), used to build screens
## without a real server.

const TransportMock := preload("res://dev/transport_mock.gd")

var transport: Transport
var packets: Array = []
var disconnects: Array = []


func before_each() -> void:
	packets = []
	disconnects = []
	transport = TransportMock.new()
	transport.packet_received.connect(func(op: int, payload: PackedByteArray) -> void: packets.append([op, payload]))
	transport.disconnected.connect(func(reason: String) -> void: disconnects.append(reason))


func test_connects_on_poll() -> void:
	watch_signals(transport)
	transport.connect_to("127.0.0.1", 7400)
	assert_false(transport.is_open())
	transport.poll()
	assert_true(transport.is_open())
	assert_signal_emitted(transport, "connected")


func test_ping_gets_pong_with_the_same_sequence() -> void:
	_open()
	transport.send_fields(Opcodes.CMSG_PING, {"sequence": 99})
	transport.poll()
	assert_eq(packets.size(), 1)
	assert_eq(packets[0][0], Opcodes.SMSG_PONG)
	assert_eq(PacketCodec.read_fields(Opcodes.SMSG_PONG, packets[0][1]), {"sequence": 99})
	assert_eq(transport.packets_sent, 1)
	assert_eq(transport.packets_received, 1)


func test_server_disconnect_reaches_the_client() -> void:
	_open()
	transport.server_disconnect("server_shutdown")
	transport.poll()
	assert_false(transport.is_open())
	assert_eq(disconnects, ["server_shutdown"])


func test_mock_is_excluded_from_exports() -> void:
	var presets := ConfigFile.new()
	assert_eq(presets.load("res://export_presets.cfg"), OK)
	var excluded: String = presets.get_value("preset.0", "exclude_filter", "")
	assert_true(excluded.contains("dev/*"), "export_presets.cfg excludes res://dev/")


func _open() -> void:
	transport.connect_to("127.0.0.1", 7400)
	transport.poll()
