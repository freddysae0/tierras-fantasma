// Maps that are not generated (a dungeon copy): their floor, their chunks and
// their doors. The dungeon is the one of the tests of system 25.
#include "game/core/game_events.hpp"
#include "game/systems/s22_worldgen/tests/worldgen_test_helpers.hpp"
#include "tests/tf_test.hpp"

using namespace tf;
using namespace tf::worldgen;
using tf::test::FakeClient;
using tf::test::TestWorld;
using tf::worldgen::test::terrain_of;

namespace {

constexpr std::uint32_t kMap = 5000;
constexpr const char* kFile = "s25_dungeons/test/prueba.json";

struct Scene {
    TestWorld tw{{"s22_worldgen", "s17_zones"}};
    WorldTerrain& terrain = terrain_of(tw);
    std::shared_ptr<const StaticMap> floor;

    Scene() {
        std::string error;
        floor = terrain.load_static_map(kFile, error);
        TF_CHECK_EQ(error, std::string());
        TF_CHECK(floor != nullptr);
    }
};

struct Announced {
    std::uint16_t map_id = 0;
    std::vector<std::uint32_t> versions;
};

std::optional<Announced> announced(FakeClient& client) {
    auto packet = client.expect(Opcode::SMSG_CHUNK_AVAILABLE);
    if (!packet) return std::nullopt;
    Announced out;
    out.map_id = packet->payload.read_u16().value_or(0);
    const auto count = packet->payload.read_u8().value_or(0);
    for (int i = 0; i < count; ++i) {
        packet->payload.read_i32();
        packet->payload.read_i32();
        out.versions.push_back(packet->payload.read_u32().value_or(0));
    }
    return out;
}

std::optional<Packet> ask_first_chunk(TestWorld& tw, FakeClient& client, std::uint16_t map_id) {
    client.send(Opcode::CMSG_CHUNK_REQUEST, [&](ByteBuffer& b) {
        b.write_u16(map_id);
        b.write_u8(1);
        b.write_i32(0);
        b.write_i32(0);
    });
    tw.tick();
    return client.expect(Opcode::SMSG_CHUNK_DATA);
}

}  // namespace

TF_TEST(static_map_answers_for_its_own_floor_and_only_while_it_is_there) {
    Scene s;
    TF_CHECK(!s.terrain.is_walkable(kMap, 5.5f, 5.5f));
    TF_CHECK(s.terrain.add_static_map(kMap, s.floor));
    TF_CHECK(!s.terrain.add_static_map(kMap, s.floor));             // in use
    TF_CHECK(!s.terrain.add_static_map(kContinentMapId, s.floor));  // the continent is not one

    TF_CHECK(s.terrain.is_walkable(kMap, 5.5f, 5.5f));
    TF_CHECK(s.terrain.is_dry_land(kMap, 5.5f, 5.5f));
    TF_CHECK(!s.terrain.is_swim_tile(kMap, 5.5f, 5.5f));
    TF_CHECK(!s.terrain.is_walkable(kMap, 0.5f, 5.5f));    // touches the wall
    TF_CHECK(!s.terrain.is_walkable(kMap, 60.5f, 5.5f));   // void
    TF_CHECK(!s.terrain.is_walkable(kMap, -1.0f, 5.5f));
    TF_CHECK(!s.terrain.is_walkable(kMap, 500.0f, 5.5f));
    TF_CHECK(!s.terrain.is_walkable(kMap + 1, 5.5f, 5.5f));

    const auto info = s.terrain.at(kMap, 5.5f, 5.5f);
    TF_CHECK(info.walkable);
    TF_CHECK_EQ(info.region_id, 0u);
    TF_CHECK_EQ(static_cast<int>(s.terrain.region(kMap, 0)->level), 10);
    const auto start = s.terrain.mark("", "start", kMap);
    TF_CHECK(start.has_value());
    TF_CHECK_EQ(start->map_id, kMap);
    TF_CHECK_EQ(start->x, 3.5f);
    const auto near = s.terrain.find_walkable_near(kMap, 0.5f, 5.5f, 4.0f);
    TF_CHECK(near && s.terrain.is_walkable(kMap, near->x, near->y));

    s.terrain.remove_static_map(kMap);
    TF_CHECK(!s.terrain.is_walkable(kMap, 5.5f, 5.5f));
    TF_CHECK(s.terrain.add_static_map(kMap, s.floor));  // the id can be used again
}

TF_TEST(static_map_copies_share_the_same_data) {
    Scene s;
    TF_CHECK(s.terrain.add_static_map(kMap, s.floor));
    TF_CHECK(s.terrain.add_static_map(kMap + 1, s.floor));
    TF_CHECK(s.terrain.static_map(kMap) == s.terrain.static_map(kMap + 1));
}

TF_TEST(static_map_versions_come_from_the_content) {
    Scene s;
    std::string error;
    const auto again = s.terrain.load_static_map(kFile, error);
    TF_CHECK_EQ(again->version, s.floor->version);
    const auto other = s.terrain.repaint_static_map(*s.floor, {{5, 5, "wall_ship"}});
    TF_CHECK(other && other->version != s.floor->version);
    TF_CHECK(s.terrain.repaint_static_map(*s.floor, {{5, 5, "no_such_terrain"}}) == nullptr);
    TF_CHECK(s.terrain.repaint_static_map(*s.floor, {{5000, 5, "deck"}}) == nullptr);

    TF_CHECK(s.terrain.add_static_map(kMap, s.floor));
    TF_CHECK(s.terrain.chunk_version(kMap, 0, 0) != s.terrain.chunk_version(kContinentMapId, 0, 0));
    TF_CHECK(!s.terrain.chunk_version(kMap, 1, 0).has_value());
}

TF_TEST(static_map_that_is_not_valid_gives_the_reason) {
    Scene s;
    std::string error;
    TF_CHECK(s.terrain.load_static_map("s25_dungeons/test/no_such_file.json", error) == nullptr);
    TF_CHECK(!error.empty());
}

TF_TEST(static_map_chunks_are_sent_to_whoever_is_on_it_and_again_when_a_door_changes) {
    Scene s;
    TF_CHECK(s.terrain.add_static_map(kMap, s.floor));
    auto client = s.tw.connect();
    // Chunk (0, 0) of the continent first: the one of the dungeon is another.
    auto& player = s.tw.spawn_player(client, {.position = {kContinentMapId, 5.5f, 5.5f}});
    s.tw.world().events().publish(PlayerEnteredWorld{player.guid(), false});
    TF_CHECK(ask_first_chunk(s.tw, client, 0).has_value());
    client.take_received();

    const Position from = player.position;
    player.position = {kMap, 5.5f, 5.5f};
    s.tw.world().events().publish(EntityMoved{player.guid(), from, player.position});
    auto offer = announced(client);
    TF_CHECK(offer.has_value());
    TF_CHECK_EQ(offer->map_id, static_cast<std::uint16_t>(kMap));
    TF_CHECK_EQ(offer->versions.size(), 1u);

    auto data = ask_first_chunk(s.tw, client, kMap);
    TF_CHECK(data.has_value());
    TF_CHECK_EQ(data->payload.read_u16().value_or(0), static_cast<std::uint16_t>(kMap));
    data->payload.read_i32();
    data->payload.read_i32();
    TF_CHECK_EQ(data->payload.read_u32().value_or(0), offer->versions[0]);
    data->payload.read_u32();
    data->payload.read_u8();  // how many corners (a varint of two bytes: 65 x 65)
    data->payload.read_u8();
    TF_CHECK_EQ(static_cast<int>(data->payload.read_u8().value_or(0)), static_cast<int>(s.floor->corners[0]));
    TF_CHECK(!ask_first_chunk(s.tw, client, kMap).has_value());  // only once
    TF_CHECK(!ask_first_chunk(s.tw, client, 0).has_value());     // not of another map

    // The door closes: a new version, that can be asked for.
    TF_CHECK(s.terrain.is_walkable(kMap, 20.5f, 6.5f));
    const auto closed = s.terrain.repaint_static_map(
        *s.floor, {{21, 5, "wall_ship"}, {21, 6, "wall_ship"}, {21, 7, "wall_ship"}, {21, 8, "wall_ship"}});
    TF_CHECK(s.terrain.replace_static_map(kMap, closed));
    TF_CHECK(!s.terrain.is_walkable(kMap, 20.5f, 6.5f));
    const auto again = announced(client);
    TF_CHECK(again && again->versions[0] != offer->versions[0]);
    TF_CHECK(ask_first_chunk(s.tw, client, kMap).has_value());
    TF_CHECK(!s.terrain.replace_static_map(kMap + 1, closed));  // nobody added it
}
