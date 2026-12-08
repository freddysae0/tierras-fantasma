class_name ByteBuffer
extends RefCounted
## Little-endian binary buffer for packet payloads, the GDScript twin of
## server/src/common/byte_buffer.hpp.
##
## A read that does not have enough data returns a zero value, consumes
## nothing and sets [member failed]. Read a whole packet, then check
## [member failed] once: a malformed packet can never read past the end.

const DEFAULT_MAX_STRING := 1024

var data := PackedByteArray()
var read_pos := 0
var failed := false


static func from_bytes(bytes: PackedByteArray) -> ByteBuffer:
	var buffer := ByteBuffer.new()
	buffer.data = bytes.duplicate()
	return buffer


func size() -> int:
	return data.size()


func remaining() -> int:
	return data.size() - read_pos


# --- Writing ---------------------------------------------------------------

func write_u8(value: int) -> void:
	var at := _grow(1)
	data.encode_u8(at, value)


func write_u16(value: int) -> void:
	var at := _grow(2)
	data.encode_u16(at, value)


func write_u32(value: int) -> void:
	var at := _grow(4)
	data.encode_u32(at, value)


func write_u64(value: int) -> void:
	var at := _grow(8)
	data.encode_u64(at, value)


func write_i32(value: int) -> void:
	var at := _grow(4)
	data.encode_s32(at, value)


## IEEE 754 single precision.
func write_f32(value: float) -> void:
	var at := _grow(4)
	data.encode_float(at, value)


## u16 length followed by the UTF-8 bytes.
func write_string(value: String) -> void:
	var bytes := value.to_utf8_buffer()
	write_u16(bytes.size())
	data.append_array(bytes)


func write_bytes(bytes: PackedByteArray) -> void:
	data.append_array(bytes)


## u16 length followed by the raw bytes (tickets, signatures…).
func write_blob(bytes: PackedByteArray) -> void:
	write_u16(bytes.size())
	data.append_array(bytes)


# --- Reading ---------------------------------------------------------------

func read_u8() -> int:
	return data.decode_u8(_take(1)) if _can_read(1) else 0


func read_u16() -> int:
	return data.decode_u16(_take(2)) if _can_read(2) else 0


func read_u32() -> int:
	return data.decode_u32(_take(4)) if _can_read(4) else 0


func read_u64() -> int:
	return data.decode_u64(_take(8)) if _can_read(8) else 0


func read_i32() -> int:
	return data.decode_s32(_take(4)) if _can_read(4) else 0


func read_f32() -> float:
	return data.decode_float(_take(4)) if _can_read(4) else 0.0


## Fails (and consumes nothing) if the declared length is above
## [param max_length] or longer than what is left.
func read_string(max_length: int = DEFAULT_MAX_STRING) -> String:
	if not _can_read(2):
		return ""
	var length := data.decode_u16(read_pos)
	if length > max_length or remaining() < 2 + length:
		failed = true
		return ""
	read_pos += 2
	var text := data.slice(read_pos, read_pos + length).get_string_from_utf8()
	read_pos += length
	return text


## Reads a u16-length blob. Fails (consuming nothing) if it is longer than
## [param max_length] or than what is left.
func read_blob(max_length: int = DEFAULT_MAX_STRING) -> PackedByteArray:
	if not _can_read(2):
		return PackedByteArray()
	var length := data.decode_u16(read_pos)
	if length > max_length or remaining() < 2 + length:
		failed = true
		return PackedByteArray()
	read_pos += 2
	var bytes := data.slice(read_pos, read_pos + length)
	read_pos += length
	return bytes


# --- Internals -------------------------------------------------------------

## Makes room for [param bytes] more bytes and returns where they start.
func _grow(bytes: int) -> int:
	var at := data.size()
	data.resize(at + bytes)
	return at


func _can_read(bytes: int) -> bool:
	if remaining() < bytes:
		failed = true
		return false
	return true


## Returns the current position and advances past [param bytes].
func _take(bytes: int) -> int:
	var at := read_pos
	read_pos += bytes
	return at
