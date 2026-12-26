// Chunk streaming of system 22 with FakeClient: SMSG_CHUNK_AVAILABLE,
// CMSG_CHUNK_REQUEST and SMSG_CHUNK_DATA (docs/sistemas/22-generacion-del-mundo.md, R15-R19).
#include "game/core/game_events.hpp"
#include "game/systems/s22_worldgen/tests/worldgen_test_helpers.hpp"
#include "tests/tf_test.hpp"

#include <set>

using namespace tf;
using namespace tf::worldgen;
using tf::test::FakeClient;
using tf::test::TestWorld;
using tf::worldgen::test::terrain_of;

namespace {

using ChunkSet = std::set<std::pair<std::int32_t, std::int32_t>>;

struct Available {
    std::uint16_t map_id = 0;
    ChunkSet chunks;
    std::set<std::uint32_t> versions;
};

Available read_available(const Packet& packet) {
    ByteBuffer b(std::span(packet.payload.data()));
    Available out;
    out.map_id = b.read_u16().value_or(0xFFFF);
    const auto count = b.read_u8().value_or(0);
    for (int i = 0; i < count; ++i) {
        const auto cx = b.read_i32().value_or(-1);
        const auto cy = b.read_i32().value_or(-1);
        out.chunks.insert({cx, cy});
        out.versions.insert(b.read_u32().value_or(0));
    }
    return out;
}

void request(FakeClient& client, std::uint16_t map_id, const std::vector<std::pair<std::int32_t, std::int32_t>>& chunks) {
    client.send(Opcode::CMSG_CHUNK_REQUEST, [&](ByteBuffer& b) {
        b.write_u16(map_id);
        b.write_u8(static_cast<std::uint8_t>(chunks.size()));
        for (const auto& [cx, cy] : chunks) {
            b.write_i32(cx);
            b.write_i32(cy);
        }
    });
}

// A player at the start location of race 1, already announced as in the world.
struct Scene {
    TestWorld tw{{"s22_worldgen"}};
    FakeClient client = tw.connect();
    Player* player = nullptr;
    std::int32_t cx = 0, cy = 0;

    Scene() {
        const auto start = *terrain_of(tw).start_location(1);
        player = &tw.spawn_player(client, {.name = "Aldara", .position = {0, start.x, start.y}});
        cx = chunk_of(start.x);
        cy = chunk_of(start.y);
        tw.world().events().publish(PlayerEnteredWorld{player->guid(), true});
        tw.tick();
    }

    void move_to(float x, float y) {
        const Position from = player->position;
        player->position.x = x;
        player->position.y = y;
        tw.world().events().publish(EntityMoved{player->guid(), from, player->position});
        tw.tick();
    }
};

}  // namespace

TF_TEST(worldgen_stream_entering_the_world_lists_the_3x3_chunks) {
    Scene s;
    auto packet = s.client.expect(Opcode::SMSG_CHUNK_AVAILABLE);
    TF_CHECK(packet.has_value());
    if (!packet) return;
    const Available available = read_available(*packet);
    TF_CHECK_EQ(available.map_id, 0);
    TF_CHECK_EQ(available.chunks.size(), 9u);
    for (int dy = -1; dy <= 1; ++dy) {
        for (int dx = -1; dx <= 1; ++dx) TF_CHECK(available.chunks.contains({s.cx + dx, s.cy + dy}));
    }
    TF_CHECK_EQ(available.versions.size(), 1u);
    TF_CHECK_EQ(*available.versions.begin(), terrain_of(s.tw).generator().chunk_version());
}

TF_TEST(worldgen_stream_request_in_radius_returns_the_chunk) {
    Scene s;
    s.client.take_received();
    request(s.client, 0, {{s.cx, s.cy}, {s.cx + 1, s.cy - 1}});
    s.tw.tick();
    TF_CHECK_EQ(s.client.count(Opcode::SMSG_CHUNK_DATA), 2u);
    auto packet = s.client.expect(Opcode::SMSG_CHUNK_DATA);
    TF_CHECK(packet.has_value());
    if (!packet) return;

    const ChunkData expected = terrain_of(s.tw).generator().generate_chunk(s.cx, s.cy);
    ByteBuffer b(std::span(packet->payload.data()));
    TF_CHECK_EQ(b.read_u16().value_or(9), 0);
    TF_CHECK_EQ(b.read_i32().value_or(-1), s.cx);
    TF_CHECK_EQ(b.read_i32().value_or(-1), s.cy);
    TF_CHECK_EQ(b.read_u32().value_or(0), expected.version);
    TF_CHECK_EQ(b.read_u32().value_or(0), expected.decal_seed);
    const auto corners = b.read_bytes().value_or(std::vector<std::uint8_t>{});
    TF_CHECK_EQ(corners.size(), 4225u);
    TF_CHECK(std::equal(corners.begin(), corners.end(), expected.corners.begin(), expected.corners.end()));
    const auto objects = b.read_u8().value_or(0);
    TF_CHECK_EQ(static_cast<std::size_t>(objects), expected.objects.size());
    for (std::size_t i = 0; i < objects; ++i) {
        TF_CHECK_EQ(b.read_u16().value_or(0), expected.objects[i].kind);
        TF_CHECK_EQ(b.read_f32().value_or(0.0f), expected.objects[i].x);
        TF_CHECK_EQ(b.read_f32().value_or(0.0f), expected.objects[i].y);
    }
    TF_CHECK_EQ(b.remaining(), 0u);
}

TF_TEST(worldgen_stream_rejects_chunks_outside_the_radius_or_map) {
    Scene s;
    s.client.take_received();
    request(s.client, 0, {{s.cx + 2, s.cy}, {s.cx, s.cy - 5}, {-1, -1}, {100000, 3}});
    request(s.client, 1, {{s.cx, s.cy}});  // another map
    s.tw.tick();
    TF_CHECK_EQ(s.client.count(Opcode::SMSG_CHUNK_DATA), 0u);
}

TF_TEST(worldgen_stream_does_not_resend_a_chunk_still_in_radius) {
    Scene s;
    request(s.client, 0, {{s.cx, s.cy}, {s.cx, s.cy}});
    s.tw.tick();
    TF_CHECK_EQ(s.client.count(Opcode::SMSG_CHUNK_DATA), 1u);
    s.client.take_received();
    request(s.client, 0, {{s.cx, s.cy}});
    s.tw.tick();
    TF_CHECK_EQ(s.client.count(Opcode::SMSG_CHUNK_DATA), 0u);
}

// Cut in combat and back in the same body (02, R43): the new client has no chunks.
TF_TEST(worldgen_stream_sends_the_chunks_again_to_who_comes_back_to_its_body) {
    Scene s;
    request(s.client, 0, {{s.cx, s.cy}});
    s.tw.tick();
    s.client.take_received();
    s.tw.world().events().publish(PlayerEnteredWorld{s.player->guid(), false, true});
    TF_CHECK_EQ(s.client.count(Opcode::SMSG_CHUNK_AVAILABLE), 1u);
    request(s.client, 0, {{s.cx, s.cy}});
    s.tw.tick();
    TF_CHECK_EQ(s.client.count(Opcode::SMSG_CHUNK_DATA), 1u);
}

TF_TEST(worldgen_stream_moving_to_another_chunk_resends_the_list) {
    Scene s;
    request(s.client, 0, {{s.cx - 1, s.cy}});
    s.tw.tick();
    s.client.take_received();

    // Inside the same chunk: nothing new.
    const float x0 = static_cast<float>(s.cx * kChunkTiles);
    const float y0 = static_cast<float>(s.cy * kChunkTiles);
    s.move_to(x0 + 10.0f, y0 + 10.0f);
    TF_CHECK_EQ(s.client.count(Opcode::SMSG_CHUNK_AVAILABLE), 0u);

    // Two chunks east: a new 3 x 3 list around the new chunk.
    s.move_to(x0 + 2 * kChunkTiles + 5.0f, y0 + 10.0f);
    auto packet = s.client.expect(Opcode::SMSG_CHUNK_AVAILABLE);
    TF_CHECK(packet.has_value());
    if (packet) TF_CHECK(read_available(*packet).chunks.contains({s.cx + 3, s.cy}));

    // The chunk it left behind can be asked for again when it comes back.
    s.move_to(x0 + 10.0f, y0 + 10.0f);
    s.client.take_received();
    request(s.client, 0, {{s.cx - 1, s.cy}});
    s.tw.tick();
    TF_CHECK_EQ(s.client.count(Opcode::SMSG_CHUNK_DATA), 1u);
}

TF_TEST(worldgen_stream_drops_malformed_and_unauthenticated_requests) {
    Scene s;
    s.client.take_received();
    s.client.send(Opcode::CMSG_CHUNK_REQUEST, [&](ByteBuffer& b) {
        b.write_u16(0);
        b.write_u8(3);  // says 3 chunks, carries 1
        b.write_i32(s.cx);
        b.write_i32(s.cy);
    });
    s.client.send(Opcode::CMSG_CHUNK_REQUEST);  // empty
    auto stranger = s.tw.connect();               // not in the world
    request(stranger, 0, {{s.cx, s.cy}});
    s.tw.tick();
    TF_CHECK_EQ(s.client.count(Opcode::SMSG_CHUNK_DATA), 0u);
    TF_CHECK_EQ(stranger.count(Opcode::SMSG_CHUNK_DATA), 0u);
}

TF_TEST(worldgen_stream_cache_unloads_chunks_nobody_is_near) {
    Scene s;
    ChunkCache& cache = terrain_of(s.tw).cache();
    request(s.client, 0, {{s.cx, s.cy}});
    s.tw.tick();
    TF_CHECK(cache.find(s.cx, s.cy) != nullptr);

    // Still near: kept for longer than the delay.
    s.tw.advance(std::chrono::seconds(70), std::chrono::milliseconds(500));
    TF_CHECK(cache.find(s.cx, s.cy) != nullptr);

    // Gone far away: kept during the delay (hysteresis), dropped after it.
    s.move_to(static_cast<float>((s.cx + 10) * kChunkTiles), static_cast<float>(s.cy * kChunkTiles));
    s.tw.advance(std::chrono::seconds(30), std::chrono::milliseconds(500));
    TF_CHECK(cache.find(s.cx, s.cy) != nullptr);
    s.tw.advance(std::chrono::seconds(35), std::chrono::milliseconds(500));
    TF_CHECK(cache.find(s.cx, s.cy) == nullptr);
}
