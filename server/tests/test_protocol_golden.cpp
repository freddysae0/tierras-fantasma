// The server must produce and read exactly the reference bytes in
// shared/protocol/golden.txt. The Godot client runs the same check, so both
// sides are proven to speak the same protocol.
#include "tf_test.hpp"

#include "common/byte_buffer.hpp"
#include "common/opcodes.hpp"
#include "common/packet.hpp"

#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <fstream>
#include <functional>
#include <map>
#include <sstream>
#include <string>
#include <vector>

namespace {

std::string to_hex(const std::vector<std::uint8_t>& bytes) {
    static const char* digits = "0123456789abcdef";
    std::string out;
    for (const auto b : bytes) {
        out += digits[b >> 4];
        out += digits[b & 0xF];
    }
    return out;
}

std::vector<std::uint8_t> from_hex(const std::string& hex) {
    std::vector<std::uint8_t> out;
    for (std::size_t i = 0; i + 1 < hex.size(); i += 2) {
        out.push_back(static_cast<std::uint8_t>(std::stoul(hex.substr(i, 2), nullptr, 16)));
    }
    return out;
}

std::vector<std::uint8_t> frame(tf::Opcode opcode, const tf::ByteBuffer& payload) {
    const auto header = tf::encode_header({opcode, static_cast<std::uint16_t>(payload.size())});
    std::vector<std::uint8_t> out(header.begin(), header.end());
    out.insert(out.end(), payload.data().begin(), payload.data().end());
    return out;
}

std::vector<std::uint8_t> ping_like(tf::Opcode opcode, std::uint32_t sequence) {
    tf::ByteBuffer payload;
    payload.write_u32(sequence);
    return frame(opcode, payload);
}

// How the server builds each named reference packet.
const std::map<std::string, std::function<std::vector<std::uint8_t>()>>& packet_builders() {
    static const std::map<std::string, std::function<std::vector<std::uint8_t>()>> builders = {
        {"ping_seq_1234", [] { return ping_like(tf::Opcode::CMSG_PING, 1234); }},
        {"pong_seq_1234", [] { return ping_like(tf::Opcode::SMSG_PONG, 1234); }},
        {"ping_seq_max", [] { return ping_like(tf::Opcode::CMSG_PING, 0xFFFFFFFFu); }},
        {"logon_result_suspended",
         [] {
             // SMSG_AUTH_LOGON_RESULT: suspended until 2027-01-01 00:00 UTC, reason for the player.
             tf::ByteBuffer payload;
             payload.write_u8(static_cast<std::uint8_t>(tf::LogonResult::LOGON_SUSPENDED));
             payload.write_u32(0);                // wait_seconds
             payload.write_u64(1798761600ull);    // suspended_until
             payload.write_string("Spam en el chat");
             payload.write_u8(0);                 // deletion_cancelled
             return frame(tf::Opcode::SMSG_AUTH_LOGON_RESULT, payload);
         }},
    };
    return builders;
}

struct GoldenLine {
    std::vector<std::string> parts;
};

std::vector<GoldenLine> load_golden() {
    std::ifstream file(std::string(TF_SHARED_DIR) + "/protocol/golden.txt");
    std::vector<GoldenLine> lines;
    std::string line;
    while (std::getline(file, line)) {
        if (line.empty() || line[0] == '#') continue;
        std::istringstream words(line);
        GoldenLine parsed;
        for (std::string word; words >> word;) parsed.parts.push_back(word);
        if (!parsed.parts.empty()) lines.push_back(parsed);
    }
    return lines;
}

}  // namespace

TF_TEST(protocol_golden_file_is_present) { TF_CHECK(!load_golden().empty()); }

TF_TEST(protocol_golden_packets_match_byte_for_byte) {
    int checked = 0;
    for (const auto& line : load_golden()) {
        if (line.parts[0] != "packet") continue;
        TF_CHECK_EQ(line.parts.size(), std::size_t(3));
        const auto it = packet_builders().find(line.parts[1]);
        TF_CHECK(it != packet_builders().end());  // every reference packet must be buildable here
        if (it == packet_builders().end()) continue;
        TF_CHECK_EQ(to_hex(it->second()), line.parts[2]);

        // And the bytes decode back to the same opcode and size.
        const auto bytes = from_hex(line.parts[2]);
        const auto header = tf::decode_header(bytes);
        TF_CHECK(header.has_value());
        if (header) TF_CHECK_EQ(int(header->size), int(bytes.size() - tf::kHeaderSize));
        ++checked;
    }
    TF_CHECK(checked > 0);
}

TF_TEST(protocol_golden_values_match_byte_for_byte) {
    int checked = 0;
    for (const auto& line : load_golden()) {
        if (line.parts[0] != "value") continue;
        TF_CHECK_EQ(line.parts.size(), std::size_t(4));
        const auto& type = line.parts[1];
        const auto& text = line.parts[2];
        const auto& hex = line.parts[3];
        tf::ByteBuffer out;
        tf::ByteBuffer in(from_hex(hex));
        if (type == "u16") {
            out.write_u16(static_cast<std::uint16_t>(std::stoul(text)));
            TF_CHECK_EQ(int(in.read_u16().value_or(0)), std::stoi(text));
        } else if (type == "i32") {
            out.write_i32(std::stoi(text));
            TF_CHECK_EQ(in.read_i32().value_or(0), std::stoi(text));
        } else if (type == "f32") {
            const float value = std::stof(text);
            out.write_f32(value);
            TF_CHECK(in.read_f32().value_or(NAN) == value);
        } else if (type == "string") {
            out.write_string(text);
            TF_CHECK_EQ(in.read_string().value_or(""), text);
        } else {
            TF_CHECK(false);  // unknown type in golden.txt
            continue;
        }
        TF_CHECK_EQ(to_hex(out.data()), hex);
        ++checked;
    }
    TF_CHECK(checked > 0);
}

TF_TEST(protocol_ping_is_accepted_before_authentication) {
    TF_CHECK_EQ(int(tf::opcode_min_state(tf::Opcode::CMSG_PING)), 0);
    TF_CHECK_EQ(int(tf::opcode_min_state(tf::Opcode::CMSG_LOGOUT_REQUEST)), 2);
}
