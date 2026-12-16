// Helpers shared by the tests of system 21: decoding its packets and putting
// players in the world the way 02 will (spawn + PlayerEnteredWorld).
#pragma once

#include "game/core/contracts/s22_terrain.hpp"
#include "game/core/game_events.hpp"
#include "tests/support/test_world.hpp"

#include <cmath>
#include <span>
#include <string>
#include <vector>

namespace tf::test::s21 {

struct ObjectCreate {
    std::uint64_t guid = 0;
    std::uint8_t type = 0;
    std::uint32_t template_id = 0;
    std::string name;
    std::uint8_t level = 0, faction = 0, race_id = 0, class_id = 0;
    std::uint8_t body_type = 0, skin_tone = 0, head = 0, hair_style = 0, hair_color = 0, beard = 0;
    float x = 0, y = 0;
    std::uint8_t facing = 0;
    float speed = 0;
    std::uint8_t is_ghost = 0;
};

inline ObjectCreate read_create(const Packet& packet) {
    ByteBuffer b(std::span(packet.payload.data()));
    ObjectCreate c;
    c.guid = b.read_u64().value_or(0);
    c.type = b.read_u8().value_or(0xFF);
    c.template_id = b.read_u32().value_or(0);
    c.name = b.read_string().value_or("");
    c.level = b.read_u8().value_or(0);
    c.faction = b.read_u8().value_or(0);
    c.race_id = b.read_u8().value_or(0);
    c.class_id = b.read_u8().value_or(0);
    c.body_type = b.read_u8().value_or(0);
    c.skin_tone = b.read_u8().value_or(0);
    c.head = b.read_u8().value_or(0);
    c.hair_style = b.read_u8().value_or(0);
    c.hair_color = b.read_u8().value_or(0);
    c.beard = b.read_u8().value_or(0);
    c.x = b.read_f32().value_or(0);
    c.y = b.read_f32().value_or(0);
    c.facing = b.read_u8().value_or(0);
    c.speed = b.read_f32().value_or(0);
    c.is_ghost = b.read_u8().value_or(0xFF);
    return c;
}

inline std::uint64_t read_guid(const Packet& packet) {
    ByteBuffer b(std::span(packet.payload.data()));
    return b.read_u64().value_or(0);
}

struct MoveAck {
    std::uint32_t sequence = 0;
    float x = 0, y = 0, speed = 0;
};

inline MoveAck read_ack(const Packet& packet) {
    ByteBuffer b(std::span(packet.payload.data()));
    MoveAck a;
    a.sequence = b.read_u32().value_or(0);
    a.x = b.read_f32().value_or(0);
    a.y = b.read_f32().value_or(0);
    a.speed = b.read_f32().value_or(0);
    return a;
}

struct MoveUpdate {
    std::uint64_t guid = 0;
    float x = 0, y = 0;
    std::uint8_t facing = 0, moving = 0;
    std::uint32_t server_tick = 0;
};

inline MoveUpdate read_update(const Packet& packet) {
    ByteBuffer b(std::span(packet.payload.data()));
    MoveUpdate u;
    u.guid = b.read_u64().value_or(0);
    u.x = b.read_f32().value_or(0);
    u.y = b.read_f32().value_or(0);
    u.facing = b.read_u8().value_or(0);
    u.moving = b.read_u8().value_or(0);
    u.server_tick = b.read_u32().value_or(0);
    return u;
}

inline std::vector<Packet> only(const std::vector<Packet>& packets, Opcode opcode) {
    std::vector<Packet> out;
    for (const auto& p : packets) {
        if (p.opcode == opcode) out.push_back(p);
    }
    return out;
}

// Spawns a player and announces it like 02 does after SMSG_LOGIN_VERIFY_WORLD.
inline Player& enter(TestWorld& tw, FakeClient& client, const std::string& name, float x, float y,
                     std::uint32_t map_id = 0) {
    PlayerSpec spec;
    spec.name = name;
    spec.position.map_id = map_id;
    spec.position.x = x;
    spec.position.y = y;
    Player& player = tw.spawn_player(client, spec);
    tw.world().events().publish(PlayerEnteredWorld{player.guid(), false});
    return player;
}

inline void send_input(FakeClient& client, std::uint32_t sequence, std::uint8_t direction) {
    client.send(Opcode::CMSG_MOVE_INPUT, [&](ByteBuffer& b) {
        b.write_u32(sequence);
        b.write_u8(direction);
    });
}

// Terrain from an ASCII map ('.' walkable), like movement_cases.json.
class AsciiTerrain final : public ITerrain {
public:
    explicit AsciiTerrain(std::vector<std::string> rows) : rows_(std::move(rows)) {}
    TerrainInfo at(std::uint32_t map_id, float x, float y) const override {
        TerrainInfo info;
        info.walkable = is_walkable(map_id, x, y);
        return info;
    }
    bool is_walkable(std::uint32_t, float x, float y) const override {
        const int tx = static_cast<int>(std::floor(x));
        const int ty = static_cast<int>(std::floor(y));
        if (ty < 0 || ty >= static_cast<int>(rows_.size())) return false;
        const auto& row = rows_[static_cast<std::size_t>(ty)];
        return tx >= 0 && tx < static_cast<int>(row.size()) && row[static_cast<std::size_t>(tx)] == '.';
    }
    std::uint64_t seed(std::uint32_t) const override { return 0; }

private:
    std::vector<std::string> rows_;
};

}  // namespace tf::test::s21
