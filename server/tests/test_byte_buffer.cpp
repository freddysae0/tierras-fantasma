#include "tf_test.hpp"

#include "common/byte_buffer.hpp"

#include <cstdint>
#include <string>

TF_TEST(byte_buffer_round_trips_integers_and_strings) {
    tf::ByteBuffer out;
    out.write_u8(0xAB);
    out.write_u16(0x1234);
    out.write_u32(0xDEADBEEF);
    out.write_u64(0x0102030405060708ull);
    out.write_i32(-42);
    out.write_string("Brumaria");

    tf::ByteBuffer in(out.data());
    TF_CHECK_EQ(in.read_u8().value_or(0), std::uint8_t(0xAB));
    TF_CHECK_EQ(in.read_u16().value_or(0), std::uint16_t(0x1234));
    TF_CHECK_EQ(in.read_u32().value_or(0), std::uint32_t(0xDEADBEEF));
    TF_CHECK_EQ(in.read_u64().value_or(0), std::uint64_t(0x0102030405060708ull));
    TF_CHECK_EQ(in.read_i32().value_or(0), std::int32_t(-42));
    TF_CHECK_EQ(in.read_string().value_or(""), std::string("Brumaria"));
    TF_CHECK_EQ(in.remaining(), std::size_t(0));
}

TF_TEST(byte_buffer_round_trips_f32_including_negatives) {
    tf::ByteBuffer out;
    out.write_f32(-12.25f);
    out.write_f32(1.5f);
    tf::ByteBuffer in(out.data());
    TF_CHECK(in.read_f32().value_or(0.0f) == -12.25f);
    TF_CHECK(in.read_f32().value_or(0.0f) == 1.5f);
    TF_CHECK(!in.read_f32().has_value());
}

TF_TEST(byte_buffer_is_little_endian) {
    tf::ByteBuffer out;
    out.write_u16(0x0102);
    TF_CHECK_EQ(int(out.data()[0]), 0x02);
    TF_CHECK_EQ(int(out.data()[1]), 0x01);
}

TF_TEST(byte_buffer_rejects_reads_past_the_end) {
    tf::ByteBuffer out;
    out.write_u16(7);
    tf::ByteBuffer in(out.data());
    TF_CHECK(!in.read_u32().has_value());
    // A failed read does not consume anything.
    TF_CHECK_EQ(in.read_u16().value_or(0), std::uint16_t(7));
}

TF_TEST(byte_buffer_rejects_truncated_strings) {
    tf::ByteBuffer out;
    out.write_u16(10);  // claims 10 bytes
    out.write_u8('a');  // but only 1 follows
    tf::ByteBuffer in(out.data());
    TF_CHECK(!in.read_string().has_value());
}

TF_TEST(byte_buffer_rejects_strings_longer_than_the_limit) {
    tf::ByteBuffer out;
    out.write_string(std::string(40, 'x'));
    tf::ByteBuffer in(out.data());
    TF_CHECK(!in.read_string(32).has_value());
}
