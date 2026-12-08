extends GutTest
## S5: packet framing and fields, checked against the bytes the server also
## checks (shared/protocol/golden.txt).

const GOLDEN := "../shared/protocol/golden.txt"


func test_encode_and_decode() -> void:
	var payload := PacketCodec.write_fields(Opcodes.CMSG_PING, {"sequence": 1234})
	var bytes := PacketCodec.encode(Opcodes.CMSG_PING, payload)
	var packet := PacketCodec.decode(bytes)
	assert_eq(packet["opcode"], Opcodes.CMSG_PING)
	assert_eq(PacketCodec.read_fields(Opcodes.CMSG_PING, packet["payload"]), {"sequence": 1234})


func test_rejects_short_header() -> void:
	assert_eq(PacketCodec.decode(PackedByteArray([1, 0, 4])), {"error": "short_header"})


func test_rejects_size_that_does_not_match() -> void:
	assert_eq(PacketCodec.decode(PackedByteArray([1, 0, 4, 0, 0xd2, 0x04])), {"error": "size_mismatch"})
	assert_eq(PacketCodec.decode(PackedByteArray([1, 0, 0, 0, 9])), {"error": "size_mismatch"})


func test_rejects_payload_above_the_limit() -> void:
	assert_eq(PacketCodec.decode(PackedByteArray([1, 0, 0xff, 0xff])), {"error": "payload_too_big"})


func test_read_fields_rejects_short_or_leftover_payload() -> void:
	assert_null(PacketCodec.read_fields(Opcodes.CMSG_PING, PackedByteArray([1, 2])))
	assert_null(PacketCodec.read_fields(Opcodes.CMSG_PING, PackedByteArray([1, 2, 3, 4, 5])))


func test_golden_packets() -> void:
	var golden := _load_golden()
	assert_true(golden["packet"].size() >= 4, "golden.txt has packets")
	for name in golden["packet"]:
		assert_true(name in ["ping_seq_1234", "pong_seq_1234", "ping_seq_max", "auth_session_ticket_ab"], "the client checks every reference packet: add %s here" % name)
	_check_packet(golden["packet"]["ping_seq_1234"], Opcodes.CMSG_PING, {"sequence": 1234})
	_check_packet(golden["packet"]["pong_seq_1234"], Opcodes.SMSG_PONG, {"sequence": 1234})
	_check_packet(golden["packet"]["ping_seq_max"], Opcodes.CMSG_PING, {"sequence": 4294967295})
	# The ticket travels as raw bytes (u16 length + 32 bytes).
	var ticket := PackedByteArray()
	ticket.resize(32)
	ticket.fill(0xab)
	_check_packet(golden["packet"]["auth_session_ticket_ab"], Opcodes.CMSG_AUTH_SESSION, {"ticket": ticket, "client_version": 1})
	var back: Variant = PacketCodec.read_fields(Opcodes.CMSG_AUTH_SESSION, PacketCodec.decode(String(golden["packet"]["auth_session_ticket_ab"]).hex_decode())["payload"])
	assert_eq(back["ticket"], ticket)


func test_golden_values() -> void:
	var values: Array = _load_golden()["value"]
	assert_true(values.size() >= 6, "golden.txt has values")
	for entry in values:
		var type: String = entry[0]
		var text: String = entry[1]
		var expected := PackedByteArray(entry[2].hex_decode())
		var value: Variant = text.to_float() if type == "f32" else (text if type == "string" else text.to_int())
		var out := ByteBuffer.new()
		PacketCodec.write_value(out, type, value)
		assert_eq(out.data.hex_encode(), expected.hex_encode(), "%s %s" % [type, text])
		var back: Variant = PacketCodec.read_value(ByteBuffer.from_bytes(expected), type)
		if type == "f32":
			assert_almost_eq(back, text.to_float(), 0.000001, "f32 %s" % text)
		else:
			assert_eq(back, value, "%s %s" % [type, text])


func _check_packet(hex: String, opcode: int, fields: Dictionary) -> void:
	var bytes := PacketCodec.encode(opcode, PacketCodec.write_fields(opcode, fields))
	assert_eq(bytes.hex_encode(), hex, Opcodes.name_of(opcode))


## {"packet": {name: hex}, "value": [[type, value, hex], ...]}
func _load_golden() -> Dictionary:
	var path := ProjectSettings.globalize_path("res://").path_join(GOLDEN).simplify_path()
	var result := {"packet": {}, "value": []}
	for raw in FileAccess.get_file_as_string(path).split("\n"):
		var line := raw.strip_edges()
		if line.is_empty() or line.begins_with("#"):
			continue
		var parts := line.split(" ")
		if parts[0] == "packet":
			result["packet"][parts[1]] = parts[2]
		elif parts[0] == "value":
			result["value"].append([parts[1], parts[2], parts[3]])
	return result


func test_arrays_and_bytes_round_trip() -> void:
	var one := {"guid": 7, "name": "Peña", "race_id": 1, "class_id": 1, "level": 12, "zone_id": 1, "body_type": 0, "skin_tone": 1,
		"head": 0, "hair_style": 2, "hair_color": 3, "beard": 0, "at_login": 0, "banned": 0, "purge_at": 0}
	var two := one.duplicate()
	two["guid"] = 8
	two["name"] = "Gorza"
	var fields := {"characters": [one, two], "last_guid": 8}
	var payload := PacketCodec.write_fields(Opcodes.SMSG_CHAR_ENUM, fields)
	assert_eq(payload[0], 2, "u8 element count first")
	assert_eq(PacketCodec.read_fields(Opcodes.SMSG_CHAR_ENUM, payload), fields)
	var session := {"ticket": PackedByteArray([1, 2, 3]), "client_version": 1}
	var back: Dictionary = PacketCodec.read_fields(Opcodes.CMSG_AUTH_SESSION, PacketCodec.write_fields(Opcodes.CMSG_AUTH_SESSION, session))
	assert_eq(back["ticket"], PackedByteArray([1, 2, 3]))


func test_array_count_larger_than_the_data_is_rejected() -> void:
	assert_null(PacketCodec.read_fields(Opcodes.SMSG_CHAR_ENUM, PackedByteArray([5, 1, 0])))
