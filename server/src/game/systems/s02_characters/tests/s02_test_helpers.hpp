// Helpers for the tests of system 02: a client that talks the character
// screen protocol through TestWorld/FakeClient and reads the answers field by
// field, as the Godot client would (shared/protocol/opcodes.json).
#pragma once

#include "common/crypto.hpp"
#include "tests/support/test_world.hpp"
#include "tests/tf_test.hpp"

#include <array>
#include <optional>
#include <string>
#include <vector>

namespace tf::test::s02 {

inline const std::string kConfig = "Characters.EnumIntervalMs = 0\nCharacters.CreatesPerHour = 100\n";

struct EnumEntry {
    std::uint64_t guid = 0;
    std::string name;
    std::uint8_t race_id = 0, class_id = 0, level = 0;
    std::uint16_t zone_id = 0;
    std::array<std::uint8_t, 6> appearance{};
    std::uint32_t at_login = 0;
    std::uint8_t banned = 0;
    std::uint64_t purge_at = 0;
};

struct EnumResult {
    std::vector<EnumEntry> characters;
    std::uint64_t last_guid = 0;
};

struct CreateReply {
    CharCreateResult result = CharCreateResult::CHAR_CREATE_ERROR;
    std::uint64_t guid = 0;
};

// Sends CMSG_AUTH_SESSION with a fresh ticket of `username` and checks AUTH_OK.
inline FakeClient authenticated(TestWorld& tw, const std::string& username = "tester") {
    auto client = tw.connect();
    const auto ticket = tw.make_ticket(username);
    client.send(Opcode::CMSG_AUTH_SESSION, [&](ByteBuffer& b) {
        b.write_bytes(crypto::from_hex(ticket).value_or(crypto::Bytes{}));
        b.write_u32(kProtocolVersion);
    });
    tw.tick();
    auto reply = client.expect(Opcode::SMSG_AUTH_RESPONSE);
    TF_CHECK(reply.has_value());
    TF_CHECK(client.session().state() == SessionState::authenticated);
    return client;
}

inline CreateReply create(TestWorld& tw, FakeClient& client, const std::string& name, std::uint8_t race = 1,
                          std::uint8_t klass = 1, std::array<std::uint8_t, 6> appearance = {}) {
    client.send(Opcode::CMSG_CHAR_CREATE, [&](ByteBuffer& b) {
        b.write_string(name);
        b.write_u8(race);
        b.write_u8(klass);
        for (auto v : appearance) b.write_u8(v);
    });
    tw.tick();
    CreateReply out;
    auto packet = client.expect(Opcode::SMSG_CHAR_CREATE);
    TF_CHECK(packet.has_value());
    if (!packet) return out;
    out.result = static_cast<CharCreateResult>(packet->payload.read_u8().value_or(0xFF));
    out.guid = packet->payload.read_u64().value_or(0);
    TF_CHECK_EQ(packet->payload.remaining(), 0u);
    return out;
}

inline std::optional<EnumResult> char_enum(TestWorld& tw, FakeClient& client) {
    client.send(Opcode::CMSG_CHAR_ENUM);
    tw.tick();
    auto packet = client.expect(Opcode::SMSG_CHAR_ENUM);
    if (!packet) return std::nullopt;
    auto& in = packet->payload;
    EnumResult out;
    const auto count = in.read_u8().value_or(0);
    for (int i = 0; i < count; ++i) {
        EnumEntry e;
        e.guid = in.read_u64().value_or(0);
        e.name = in.read_string().value_or("");
        e.race_id = in.read_u8().value_or(0);
        e.class_id = in.read_u8().value_or(0);
        e.level = in.read_u8().value_or(0);
        e.zone_id = in.read_u16().value_or(0);
        for (auto& v : e.appearance) v = in.read_u8().value_or(0);
        e.at_login = in.read_u32().value_or(0);
        e.banned = in.read_u8().value_or(0);
        e.purge_at = in.read_u64().value_or(0);
        out.characters.push_back(e);
    }
    out.last_guid = in.read_u64().value_or(0);
    TF_CHECK_EQ(in.remaining(), 0u);
    return out;
}

inline void login(TestWorld& tw, FakeClient& client, std::uint64_t guid) {
    client.send(Opcode::CMSG_PLAYER_LOGIN, [&](ByteBuffer& b) { b.write_u64(guid); });
    tw.tick();
    tw.tick();  // follow-ups that wait for a save run on the next tick
}

inline std::optional<std::uint8_t> first_u8(FakeClient& client, Opcode opcode) {
    auto packet = client.expect(opcode);
    if (!packet) return std::nullopt;
    return packet->payload.read_u8();
}

inline std::int64_t db_int(TestWorld& tw, const std::string& sql) {
    auto s = tw.characters_db().prepare(sql);
    return s.step() ? s.column_int(0) : -1;
}

inline double db_double(TestWorld& tw, const std::string& sql) {
    auto s = tw.characters_db().prepare(sql);
    return s.step() ? s.column_double(0) : -1.0;
}

inline std::string counter_of(std::uint64_t guid) { return std::to_string(ObjectGuid{guid}.counter()); }

}  // namespace tf::test::s02
