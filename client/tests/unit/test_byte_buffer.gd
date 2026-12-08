extends GutTest
## S5: ByteBuffer, the twin of the server's.


func test_round_trip_of_every_type() -> void:
	var out := ByteBuffer.new()
	out.write_u8(255)
	out.write_u16(65535)
	out.write_u32(4294967295)
	out.write_u64(1 << 40)
	out.write_i32(-42)
	out.write_f32(-12.25)
	out.write_string("Peña del Águila ¿sí?")
	var back := ByteBuffer.from_bytes(out.data)
	assert_eq(back.read_u8(), 255)
	assert_eq(back.read_u16(), 65535)
	assert_eq(back.read_u32(), 4294967295)
	assert_eq(back.read_u64(), 1 << 40)
	assert_eq(back.read_i32(), -42)
	assert_eq(back.read_f32(), -12.25)
	assert_eq(back.read_string(), "Peña del Águila ¿sí?")
	assert_false(back.failed)
	assert_eq(back.remaining(), 0)


func test_little_endian() -> void:
	var out := ByteBuffer.new()
	out.write_u16(0x1234)
	assert_eq(out.data.hex_encode(), "3412")


func test_reading_past_the_end_fails_and_consumes_nothing() -> void:
	var buffer := ByteBuffer.from_bytes(PackedByteArray([1, 2, 3]))
	assert_eq(buffer.read_u32(), 0)
	assert_true(buffer.failed)
	assert_eq(buffer.remaining(), 3)


func test_string_longer_than_the_data_fails() -> void:
	var buffer := ByteBuffer.from_bytes(PackedByteArray([10, 0, 65, 66]))  # says 10 bytes, has 2
	assert_eq(buffer.read_string(), "")
	assert_true(buffer.failed)
	assert_eq(buffer.remaining(), 4)


func test_string_above_the_limit_fails() -> void:
	var out := ByteBuffer.new()
	out.write_string("abcdef")
	var buffer := ByteBuffer.from_bytes(out.data)
	assert_eq(buffer.read_string(5), "")
	assert_true(buffer.failed)
