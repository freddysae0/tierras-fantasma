extends GutTest
## S6: handler table by opcode and session state.

var dispatcher: PacketDispatcher
var events: Array = []
var received: Array = []


func before_each() -> void:
	events = []
	received = []
	dispatcher = PacketDispatcher.new()
	dispatcher.log_event = func(event: String, fields: Dictionary) -> void: events.append([event, fields])


func test_accepts_in_the_right_state() -> void:
	dispatcher.register(Opcodes.SMSG_PONG, func(fields: Dictionary) -> void: received.append(fields))
	var payload := PacketCodec.write_fields(Opcodes.SMSG_PONG, {"sequence": 7})
	assert_eq(dispatcher.dispatch(Opcodes.SMSG_PONG, payload), PacketDispatcher.Result.HANDLED)
	assert_eq(received, [{"sequence": 7}])


func test_drops_packets_from_a_later_state() -> void:
	dispatcher.register(Opcodes.SMSG_CHAR_ENUM, func(fields: Dictionary) -> void: received.append(fields))
	assert_eq(dispatcher.dispatch(Opcodes.SMSG_CHAR_ENUM, PackedByteArray()), PacketDispatcher.Result.DROPPED_STATE)
	assert_eq(received, [])
	assert_eq(events[0][0], "net.packet_dropped")
	assert_eq(events[0][1]["reason"], "state")
	dispatcher.state = Opcodes.STATE_AUTHENTICATED
	var empty_list := PacketCodec.write_fields(Opcodes.SMSG_CHAR_ENUM, {"characters": [], "last_guid": 0})
	assert_eq(dispatcher.dispatch(Opcodes.SMSG_CHAR_ENUM, empty_list), PacketDispatcher.Result.HANDLED)


func test_drops_unknown_opcodes() -> void:
	assert_eq(dispatcher.dispatch(0x7777, PackedByteArray()), PacketDispatcher.Result.DROPPED_UNKNOWN)
	assert_eq(events[0][1], {"opcode": "0x7777", "reason": "unknown"})


func test_drops_malformed_payloads() -> void:
	dispatcher.register(Opcodes.SMSG_PONG, func(fields: Dictionary) -> void: received.append(fields))
	assert_eq(dispatcher.dispatch(Opcodes.SMSG_PONG, PackedByteArray([1])), PacketDispatcher.Result.DROPPED_MALFORMED)
	assert_eq(received, [])


func test_reports_known_opcode_without_handler() -> void:
	assert_eq(dispatcher.dispatch(Opcodes.SMSG_PONG, PackedByteArray([0, 0, 0, 0])), PacketDispatcher.Result.NO_HANDLER)
