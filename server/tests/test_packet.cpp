#include "tf_test.hpp"

#include "common/opcodes.hpp"
#include "common/packet.hpp"

#include <array>
#include <cstdint>
#include <string>

TF_TEST(packet_header_round_trips) {
    const auto bytes = tf::encode_header({tf::Opcode::CMSG_PING, 12});
    const auto header = tf::decode_header(bytes);
    TF_CHECK(header.has_value());
    TF_CHECK(header->opcode == tf::Opcode::CMSG_PING);
    TF_CHECK_EQ(header->size, std::uint16_t(12));
}

TF_TEST(packet_header_rejects_short_input) {
    const std::array<std::uint8_t, 3> bytes{1, 0, 0};
    TF_CHECK(!tf::decode_header(bytes).has_value());
}

TF_TEST(packet_header_rejects_oversized_payload) {
    auto bytes = tf::encode_header({tf::Opcode::CMSG_PING, 0});
    bytes[2] = 0xFF;  // size = 0xFFFF, above kMaxPayloadSize
    bytes[3] = 0xFF;
    TF_CHECK(!tf::decode_header(bytes).has_value());
}

TF_TEST(opcodes_have_readable_names) {
    TF_CHECK_EQ(std::string(tf::opcode_name(tf::Opcode::CMSG_PING)), std::string("CMSG_PING"));
    TF_CHECK_EQ(std::string(tf::opcode_name(static_cast<tf::Opcode>(0xFFFF))), std::string("UNKNOWN"));
}
