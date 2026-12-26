// Zones, post houses, rest and named places on the real world: the regions of
// zones.json, the plans of 22 and what a character knows of the map
// (docs/sistemas/17, "Lugares con nombre").
#include "game/systems/s17_zones/tests/zones_fixture.hpp"
#include "game/systems/s22_worldgen/tests/worldgen_test_helpers.hpp"

using namespace tf;
using namespace tf::test;
using namespace tf::test::s17;

namespace {

struct RealWorld {
    TestWorld tw{{"s17_zones", "s22_worldgen"}};
    zones::Zones& zones() { return *static_cast<zones::Zones*>(tw.world().services().get<IZones>()); }
    const ITerrain& terrain() { return *tw.world().services().get<ITerrain>(); }
    PointOfInterest place(const std::string& key) { return terrain().place(key).value(); }
    Position mark(const std::string& key, const std::string& name) { return terrain().mark(key, name).value(); }

    Player& player(FakeClient& client, const Position& at) {
        PlayerSpec spec;
        spec.position = at;
        return tw.spawn_player(client, spec);
    }
    void walk(Player& p, const Position& to) {
        const Position from = p.position;
        p.position = to;
        tw.world().events().publish(EntityMoved{p.guid(), from, to});
    }
};

struct MapPlace {
    std::uint32_t poi_id = 0, zone_id = 0;
    std::uint8_t kind = 0;
    std::string name;
    float x = 0, y = 0;
};

std::vector<MapPlace> read_places(const Packet& packet, bool& more) {
    auto b = body(packet);
    more = b.read_u8().value_or(9) == 1;
    std::vector<MapPlace> out(b.read_u8().value_or(0));
    for (auto& p : out) {
        p.poi_id = b.read_u32().value_or(0);
        p.kind = b.read_u8().value_or(0);
        p.zone_id = b.read_u32().value_or(0);
        p.name = b.read_string().value_or("");
        p.x = b.read_f32().value_or(0);
        p.y = b.read_f32().value_or(0);
    }
    TF_CHECK_EQ(b.remaining(), 0u);
    return out;
}

}  // namespace

TF_TEST(zones_real_world_places_belong_to_the_zone_of_their_key) {
    RealWorld w;
    TF_CHECK(w.tw.installed_ok());
    int checked = 0;
    for (const PoiKind kind : {PoiKind::town, PoiKind::hamlet, PoiKind::camp, PoiKind::landmark}) {
        for (const auto& poi : w.terrain().points_of_interest(0, kind)) {
            const auto from = poi.key.find('_') + 1;
            const auto zone_id = static_cast<std::uint32_t>(std::stoul(poi.key.substr(from)));
            const auto* zone = w.zones().zone_at(pos(poi.x, poi.y));
            TF_CHECK(zone && zone->zone_id == zone_id);
            ++checked;
        }
    }
    TF_CHECK(checked > 100);
    for (const auto& poi : w.terrain().points_of_interest(0, PoiKind::capital)) {
        // The whole city, although some of them reach the next region.
        for (const char* mark : {"plaza", "gate_1", "bank", "inn"}) {
            const auto* zone = w.zones().zone_at(w.mark(poi.key, mark));
            TF_CHECK(zone && zone->capital && zone->name == poi.name);
        }
    }
}

TF_TEST(zones_real_world_you_rest_in_a_city_and_at_the_inn_of_a_town) {
    RealWorld w;
    TF_CHECK(w.zones().is_rest_area(w.mark("city_human", "gate_2")));  // 37 tiles from the square
    TF_CHECK(w.zones().is_rest_area(w.mark("town_20", "inn")));
    TF_CHECK(w.zones().is_rest_area(w.mark("start_human", "inn")));  // R15: every village with an inn
    TF_CHECK(!w.zones().is_rest_area(w.mark("start_human", "gate_2")));
    TF_CHECK(!w.zones().is_rest_area(w.mark("town_20", "gate_2")));
    TF_CHECK(!w.zones().is_rest_area(w.mark("hamlet_20", "plaza")));
}

TF_TEST(zones_real_world_post_houses_stand_at_their_mark_and_reach_every_town) {
    RealWorld w;
    const auto& network = w.zones().taxi(0);
    for (const char* key : {"city_elf", "town_20", "town_41"}) {
        const auto* node = network.node(w.place(key).poi_id);
        TF_CHECK(node != nullptr);
        if (!node) continue;
        const auto post = w.mark(key, "flight");
        TF_CHECK(zones::tile_distance(node->position, post) <= 1.5f);
        TF_CHECK(w.terrain().is_walkable(0, node->position.x, node->position.y));
        TF_CHECK(node->name.find(w.place(key).name) != std::string::npos);
    }
    for (const auto& town : w.terrain().points_of_interest(0, PoiKind::town)) {
        // From the port where you land on its continent.
        for (const auto& port : w.terrain().points_of_interest(0, PoiKind::port)) {
            if (port.continent_id != town.continent_id) continue;
            const auto route = network.route(port.poi_id, town.poi_id, [&](const zones::TaxiNode& n) {
                return n.faction == town.faction || n.faction == Faction::none;
            });
            TF_CHECK(!route.empty());
        }
    }
}

TF_TEST(zones_named_places_are_announced_once_and_remembered) {
    RealWorld w;
    auto client = w.tw.connect();
    const auto start = w.place("start_human");
    Player& p = w.player(client, pos(start.x, start.y));
    std::vector<PlaceEntered> entered;
    w.tw.world().events().subscribe<PlaceEntered>([&](const PlaceEntered& e) { entered.push_back(e); });
    w.tw.world().events().publish(PlayerEnteredWorld{p.guid(), true});
    TF_CHECK_EQ(entered.size(), 1u);
    if (entered.empty()) return;
    TF_CHECK_EQ(entered[0].key, std::string("start_human"));
    TF_CHECK(entered[0].first);
    bool more = true;
    auto packet = client.expect(Opcode::SMSG_MAP_PLACES);
    TF_CHECK(packet.has_value());
    if (packet) {
        const auto places = read_places(*packet, more);
        TF_CHECK(!more && places.size() == 1);
        TF_CHECK(places[0].poi_id == start.poi_id && places[0].kind == 1 && places[0].zone_id == 1);
        TF_CHECK_EQ(places[0].name, start.name);
        TF_CHECK(places[0].x == start.x && places[0].y == start.y);
    }

    const auto town = w.place("town_20");
    w.walk(p, w.mark("town_20", "plaza"));
    TF_CHECK_EQ(entered.size(), 2u);
    packet = client.expect(Opcode::SMSG_MAP_PLACES);
    TF_CHECK(packet.has_value());
    if (packet) TF_CHECK_EQ(read_places(*packet, more).at(0).name, town.name);
    w.walk(p, w.mark("town_20", "inn"));  // still there
    TF_CHECK_EQ(entered.size(), 2u);
    w.walk(p, pos(town.x + 60.0f, town.y));
    w.walk(p, w.mark("town_20", "plaza"));  // back: the event again (quests), not the discovery
    TF_CHECK_EQ(entered.size(), 3u);
    if (entered.size() == 3) TF_CHECK(!entered[2].first);
    TF_CHECK_EQ(client.count(Opcode::SMSG_MAP_PLACES), 0u);

    // Entering the world again: all of them in one message.
    w.tw.world().events().publish(PlayerEnteredWorld{p.guid(), false});
    packet = client.expect(Opcode::SMSG_MAP_PLACES);
    TF_CHECK(packet.has_value());
    if (packet) TF_CHECK_EQ(read_places(*packet, more).size(), 2u);
    auto rows = w.tw.characters_db().prepare("SELECT COUNT(*) FROM character_place WHERE guid = ?1");
    rows.bind(1, static_cast<std::int64_t>(p.guid().counter()));
    rows.step();
    TF_CHECK_EQ(rows.column_int(0), 2);
}

// More than 100 places do not fit in one message of 100.
TF_TEST(zones_named_places_are_sent_in_several_messages) {
    RealWorld w;
    auto client = w.tw.connect();
    Player& p = w.player(client, pos(10, 10));
    auto& state = p.get_or_add<zones::ZoneState>();
    std::size_t known = 0;
    for (std::size_t kind = 1; kind < kPoiKindCount; ++kind) {
        for (const auto& poi : w.terrain().points_of_interest(0, static_cast<PoiKind>(kind))) {
            if (poi.name.empty()) continue;
            state.places.insert(poi.poi_id);
            ++known;
        }
    }
    state.places.insert(999999);  // of another world: ignored
    TF_CHECK(known > 200);
    w.tw.world().events().publish(PlayerEnteredWorld{p.guid(), false});
    bool more = true;
    std::size_t sent = 0;
    while (more) {
        const auto packet = client.expect(Opcode::SMSG_MAP_PLACES);
        TF_CHECK(packet.has_value());
        if (!packet) return;
        const auto part = read_places(*packet, more).size();
        TF_CHECK_EQ(part, std::min<std::size_t>(100, known - sent));
        sent += part;
    }
    TF_CHECK_EQ(sent, known);
}

// The insignia was bound where there is a wall now.
TF_TEST(zones_the_hearthstone_never_leaves_you_inside_a_wall) {
    RealWorld w;
    auto client = w.tw.connect();
    Player& p = w.player(client, w.mark("town_20", "plaza"));
    zones::BindPoint bind;
    const auto city = w.place("city_human");
    bind.position = pos(city.x + 0.5f, city.y - 4.5f);  // the fountain of the square
    TF_CHECK(!w.terrain().is_walkable(0, bind.position.x, bind.position.y));
    p.get_or_add<zones::ZoneState>().bind = bind;
    client.send(Opcode::CMSG_USE_HEARTHSTONE);
    w.tw.advance(std::chrono::seconds(11), std::chrono::milliseconds(500));
    TF_CHECK(w.terrain().is_walkable(0, p.position.x, p.position.y));
    TF_CHECK(zones::tile_distance(p.position, bind.position) < 10.0f);
}
