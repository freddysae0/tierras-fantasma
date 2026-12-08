class_name PacketCodec
extends RefCounted
## Packet framing and field (de)serialisation, the GDScript twin of
## server/src/common/packet.hpp.
##
## Wire format: header (opcode u16 + payload size u16, little-endian) followed
## by the payload. The payload fields of each opcode come from
## Opcodes.FIELDS, generated from shared/protocol/opcodes.json, so nobody
## writes a serialiser by hand.

const HEADER_SIZE := 4
const MAX_PAYLOAD_SIZE := 16 * 1024


## Header + payload, ready to send.
static func encode(opcode: int, payload: PackedByteArray) -> PackedByteArray:
	assert(payload.size() <= MAX_PAYLOAD_SIZE, "Payload too big for %s" % Opcodes.name_of(opcode))
	var buffer := ByteBuffer.new()
	buffer.write_u16(opcode)
	buffer.write_u16(payload.size())
	buffer.write_bytes(payload)
	return buffer.data


## Splits one received packet. Returns {"opcode": int, "payload": PackedByteArray},
## or {"error": String} if the bytes are not exactly one valid packet.
static func decode(bytes: PackedByteArray) -> Dictionary:
	if bytes.size() < HEADER_SIZE:
		return {"error": "short_header"}
	var opcode := bytes.decode_u16(0)
	var size := bytes.decode_u16(2)
	if size > MAX_PAYLOAD_SIZE:
		return {"error": "payload_too_big"}
	if bytes.size() != HEADER_SIZE + size:
		return {"error": "size_mismatch"}
	return {"opcode": opcode, "payload": bytes.slice(HEADER_SIZE)}


## Arrays carry their element count in a u8.
const MAX_ARRAY_LENGTH := 255


## Serialises [param values] (field name -> value) in the order Opcodes.FIELDS
## declares. A missing field is a programming error. Arrays are Arrays of
## Dictionaries with the element fields.
static func write_fields(opcode: int, values: Dictionary) -> PackedByteArray:
	var buffer := ByteBuffer.new()
	_write_struct(buffer, Opcodes.FIELDS.get(opcode, []), values, Opcodes.name_of(opcode))
	return buffer.data


## Reads the fields of [param opcode]. Returns null if the payload is short,
## malformed or has bytes left over.
static func read_fields(opcode: int, payload: PackedByteArray) -> Variant:
	var buffer := ByteBuffer.from_bytes(payload)
	var values := _read_struct(buffer, Opcodes.FIELDS.get(opcode, []))
	if buffer.failed or buffer.remaining() != 0:
		return null
	return values


static func _write_struct(buffer: ByteBuffer, fields: Array, values: Dictionary, context: String) -> void:
	for field in fields:
		var name: String = field[0]
		assert(values.has(name), "%s needs the field %s" % [context, name])
		if field[1] == "array":
			var items: Array = values[name]
			assert(items.size() <= MAX_ARRAY_LENGTH, "%s.%s has too many elements" % [context, name])
			buffer.write_u8(items.size())
			for item in items:
				_write_struct(buffer, field[2], item, "%s.%s" % [context, name])
		else:
			write_value(buffer, field[1], values[name])


static func _read_struct(buffer: ByteBuffer, fields: Array) -> Dictionary:
	var values := {}
	for field in fields:
		if field[1] == "array":
			var count := buffer.read_u8()
			var items: Array[Dictionary] = []
			for i in count:
				if buffer.failed:
					break
				items.append(_read_struct(buffer, field[2]))
			values[field[0]] = items
		else:
			values[field[0]] = read_value(buffer, field[1])
	return values


static func write_value(buffer: ByteBuffer, type: String, value: Variant) -> void:
	match type:
		"u8": buffer.write_u8(value)
		"u16": buffer.write_u16(value)
		"u32": buffer.write_u32(value)
		"u64": buffer.write_u64(value)
		"i32": buffer.write_i32(value)
		"f32": buffer.write_f32(value)
		"string": buffer.write_string(value)
		"bytes": buffer.write_blob(value)
		_: assert(false, "Unknown field type %s" % type)


static func read_value(buffer: ByteBuffer, type: String) -> Variant:
	match type:
		"u8": return buffer.read_u8()
		"u16": return buffer.read_u16()
		"u32": return buffer.read_u32()
		"u64": return buffer.read_u64()
		"i32": return buffer.read_i32()
		"f32": return buffer.read_f32()
		"string": return buffer.read_string(MAX_PAYLOAD_SIZE)  # the payload size already bounds it
		"bytes": return buffer.read_blob(MAX_PAYLOAD_SIZE)
	assert(false, "Unknown field type %s" % type)
	return null
