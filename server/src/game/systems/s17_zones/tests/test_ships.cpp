// S6 of odd/tasks/mundo-grande.md: the ships between continents, and post
// houses that never cross the sea.
#include "game/systems/s17_zones/tests/zones_fixture.hpp"

using namespace tf;
using namespace tf::test;
using namespace tf::test::s17;
using namespace tf::zones;
using std::chrono::milliseconds;

namespace {

ShipLines two_ports() {
    std::string error;
    const auto json = nlohmann::json::parse(R"({"every_s": 60, "stagger_s": 7, "speed_tiles_per_s": 10, "board_radius": 20, "ship_entry": 132,
        "routes": [{"id": 1, "ends": [{"port": "a", "jetty": 1, "lane": [[100, 100], [0, 100]]},
                                      {"port": "b", "jetty": 2, "lane": [[1000, 500], [1000, 400], [1100, 400]]}]}]})");
    return parse_ship_lines(json, error).value_or(ShipLines{});
}

PointOfInterest port(std::uint32_t id, const std::string& key, const Position& at, std::uint8_t continent) {
    PointOfInterest p;
    p.poi_id = id;
    p.kind = PoiKind::port;
    p.key = key;
    p.name = key;
    p.x = at.x;
    p.y = at.y;
    p.continent_id = continent;
    return p;
}

// Route 3 of the real data, from Lindes to Franco, with a captain at each port.
struct Crossing {
    ZonesWorld zw;
    std::shared_ptr<FakeTerrain> terrain = std::make_shared<FakeTerrain>();
    const ShipRoute* route = nullptr;
    Creature* captain = nullptr;
    Position from, to;  // the jetties

    Crossing() {
        route = zw.zones().ships().lines().find(3);
        std::uint32_t id = 900;
        for (const auto& end : route->ends) {
            Position jetty = end.lane.front();
            jetty.x += 5.0f;
            terrain->pois.push_back(port(id++, end.port, jetty, static_cast<std::uint8_t>(id)));
            terrain->marks[end.port + "/pier_" + std::to_string(end.jetty)] = jetty;
        }
        from = terrain->marks.at(route->ends[0].port + "/pier_" + std::to_string(route->ends[0].jetty));
        to = terrain->marks.at(route->ends[1].port + "/pier_" + std::to_string(route->ends[1].jetty));
        zw.tw.world().services().provide<ITerrain>(terrain);
        captain = &zw.npc(from, NpcFlag::ship_captain);
    }

    void board(FakeClient& client, std::uint32_t route_id = 3) {
        ByteBuffer b;
        b.write_u64(captain->guid().raw);
        b.write_u32(route_id);
        client.send({Opcode::CMSG_SHIP_BOARD, std::move(b)});
        zw.tw.tick();
    }
};

struct Reply {
    ShipResult result = static_cast<ShipResult>(0xFF);
    std::uint32_t seconds = 0;
};

Reply ship_result(FakeClient& client) {
    Reply reply;
    if (auto packet = client.expect(Opcode::SMSG_SHIP_RESULT)) {
        auto b = body(*packet);
        reply.result = static_cast<ShipResult>(b.read_u8().value_or(0xFF));
        b.read_u32();
        reply.seconds = b.read_u32().value_or(0);
    }
    return reply;
}

TeleportCause teleport_cause(FakeClient& client) {
    auto packet = client.expect(Opcode::SMSG_TELEPORT);
    if (!packet) return static_cast<TeleportCause>(0xFF);
    auto b = body(*packet);
    b.read_u32(), b.read_f32(), b.read_f32(), b.read_u8();
    return static_cast<TeleportCause>(b.read_u8().value_or(0xFF));
}

}  // namespace

TF_TEST(ships_two_per_route_always_on_time) {
    const auto lines = two_ports();
    TF_CHECK_EQ(lines.routes.size(), 1u);
    if (lines.routes.empty()) return;
    const ShipRoute& route = lines.routes[0];
    TF_CHECK_EQ(crossing_ms(lines, route), 30000u);
    const auto start = 60000 * 10 + 7000;  // staggered: it leaves on the 7th second
    TF_CHECK_EQ(next_departure_ms(lines, route, start), 60000u);
    TF_CHECK_EQ(next_departure_ms(lines, route, start - 1000), 1000u);

    const auto one = ship_at(lines, route, 0, start), other = ship_at(lines, route, 1, start);
    TF_CHECK(one.from != other.from);  // one leaves each port
    for (int ship = 0; ship < kShipsPerRoute; ++ship) {
        const auto leaving = ship_at(lines, route, ship, start);
        TF_CHECK_EQ(leaving.position.x, route.ends[leaving.from].lane.front().x);
        TF_CHECK(!leaving.moored);
        const auto sailing = ship_at(lines, route, ship, start + 5000);
        TF_CHECK_EQ(tile_distance(leaving.position, sailing.position), 50.0f);
        TF_CHECK(!sailing.out_at_sea);
        const bool long_lane = leaving.from == 1;  // 20 s to leave b, 10 s to leave a
        TF_CHECK_EQ(ship_at(lines, route, ship, start + 15000).out_at_sea, !long_lane);
        const auto moored = ship_at(lines, route, ship, start + 31000);
        TF_CHECK(moored.moored);
        TF_CHECK_EQ(moored.position.y, route.ends[moored.to].lane.front().y);
        const auto next = ship_at(lines, route, ship, start + 60000);
        TF_CHECK_EQ(next.from, moored.to);  // it goes back from where it waited
        TF_CHECK_EQ(next.voyage, moored.voyage + 1);
    }
}

TF_TEST(ships_data_that_makes_no_sense_is_refused) {
    std::string error;
    auto json = nlohmann::json::parse(R"({"every_s": 30, "stagger_s": 0, "speed_tiles_per_s": 1, "board_radius": 20, "ship_entry": 0,
        "routes": [{"id": 1, "ends": [{"port": "a", "jetty": 1, "lane": [[0, 0], [90, 0]]}, {"port": "b", "jetty": 1, "lane": [[0, 9], [90, 9]]}]}]})");
    TF_CHECK(!parse_ship_lines(json, error));  // it would never be at the jetty
    json["speed_tiles_per_s"] = 20;
    TF_CHECK(parse_ship_lines(json, error).has_value());
    json["routes"][0]["ends"][0]["lane"] = nlohmann::json::array();
    TF_CHECK(!parse_ship_lines(json, error));
}

TF_TEST(ships_captain_tells_where_they_go) {
    Crossing c;
    auto client = c.zw.tw.connect();
    c.zw.player(client, "Aldara", c.from);
    ByteBuffer ask;
    ask.write_u64(c.captain->guid().raw);
    client.send({Opcode::CMSG_SHIP_ROUTES, std::move(ask)});
    c.zw.tw.tick();
    auto packet = client.expect(Opcode::SMSG_SHIP_ROUTES);
    TF_CHECK(packet.has_value());
    if (!packet) return;
    auto b = body(*packet);
    TF_CHECK_EQ(b.read_u8().value_or(0), 1);  // the other routes have no port in this world
    TF_CHECK_EQ(b.read_u32().value_or(0), 3u);
    TF_CHECK_EQ(b.read_string().value_or(""), c.route->ends[1].port);
}

TF_TEST(ships_carry_both_factions_to_the_other_continent) {
    for (const Faction faction : {Faction::seal, Faction::veil}) {
        Crossing c;
        auto client = c.zw.tw.connect();
        Player& p = c.zw.player(client, "Aldara", c.from, 25, faction, faction == Faction::seal ? 1 : 5);
        c.board(client);
        const auto passage = ship_result(client);
        TF_CHECK(passage.result == ShipResult::SHIP_PASSAGE);
        TF_CHECK(passage.seconds > 0 && passage.seconds <= 60);
        TF_CHECK(!c.zw.zones().is_traveling(p));  // free to walk around the port meanwhile

        c.zw.tw.advance(milliseconds(passage.seconds * 1000 + 100));
        const auto leaving = ship_result(client);
        TF_CHECK(leaving.result == ShipResult::SHIP_DEPARTED);
        TF_CHECK(c.zw.zones().is_traveling(p));
        TF_CHECK(tile_distance(p.position, c.from) < 12.0f);

        c.zw.tw.advance(milliseconds(leaving.seconds * 1000 + 200));
        TF_CHECK(teleport_cause(client) == TeleportCause::TELEPORT_SHIP_CROSSING);
        TF_CHECK(teleport_cause(client) == TeleportCause::TELEPORT_SHIP_ARRIVAL);
        TF_CHECK(!c.zw.zones().is_traveling(p));
        TF_CHECK_EQ(p.position.x, c.to.x);
        TF_CHECK_EQ(p.position.y, c.to.y);
        TF_CHECK_EQ(c.zw.money->wallet[p.guid().raw], 0u);  // free, as nobody may be left out of a continent
    }
}

TF_TEST(ships_do_not_wait_for_who_walks_away) {
    Crossing c;
    auto client = c.zw.tw.connect();
    Player& p = c.zw.player(client, "Aldara", c.from);
    c.board(client);
    const auto passage = ship_result(client);
    c.zw.zones().teleport(p, pos(c.from.x + 80.0f, c.from.y));
    c.zw.tw.advance(milliseconds(passage.seconds * 1000 + 100));
    TF_CHECK(ship_result(client).result == ShipResult::SHIP_MISSED);
    TF_CHECK(!c.zw.zones().is_traveling(p));
}

TF_TEST(ships_refuse_what_is_not_allowed) {
    Crossing c;
    auto client = c.zw.tw.connect();
    Player& p = c.zw.player(client, "Aldara", c.from);
    c.board(client, 6);  // leaves from another port
    TF_CHECK(ship_result(client).result == ShipResult::SHIP_UNKNOWN_ROUTE);
    c.zw.combat->fighting.insert(p.guid().raw);
    c.board(client);
    TF_CHECK(ship_result(client).result == ShipResult::SHIP_NOT_ALLOWED);
    c.zw.combat->fighting.clear();
    c.zw.zones().teleport(p, pos(c.from.x + 30.0f, c.from.y));
    c.board(client);
    TF_CHECK(ship_result(client).result == ShipResult::SHIP_TOO_FAR);
}

TF_TEST(ships_leaving_the_game_on_board_arrives) {
    Crossing c;
    auto client = c.zw.tw.connect();
    Player& p = c.zw.player(client, "Aldara", c.from);
    c.board(client);
    c.zw.tw.advance(milliseconds(ship_result(client).seconds * 1000 + 3000));
    TF_CHECK(c.zw.zones().is_traveling(p));
    c.zw.zones().on_leaving_world(PlayerLeavingWorld{p.guid()});
    TF_CHECK_EQ(p.position.x, c.to.x);
    TF_CHECK(!c.zw.zones().is_traveling(p));
}

TF_TEST(zones_post_houses_never_cross_the_sea) {
    std::vector<PointOfInterest> pois;
    auto add = [&](std::uint32_t id, PoiKind kind, float x, Faction faction, std::uint8_t continent) {
        PointOfInterest p = port(id, "p" + std::to_string(id), pos(x, 0), continent);
        p.kind = kind;
        p.faction = faction;
        pois.push_back(p);
    };
    add(1, PoiKind::capital, 0, Faction::seal, 1);
    add(2, PoiKind::town, 100, Faction::seal, 1);
    add(3, PoiKind::port, 200, Faction::none, 1);
    add(4, PoiKind::port, 210, Faction::none, 5);  // very close, but on the other shore
    add(5, PoiKind::camp, 300, Faction::seal, 5);
    add(6, PoiKind::camp, 320, Faction::veil, 5);
    add(7, PoiKind::breach, 400, Faction::none, 5);
    const auto network = TaxiNetwork::build(pois, [](const PointOfInterest& p) { return p.name; });
    auto as = [](Faction faction) {
        return [faction](const TaxiNode& n) { return n.faction == Faction::none || n.faction == faction; };
    };
    TF_CHECK(!network.route(1, 3, as(Faction::seal)).empty());
    TF_CHECK(network.route(1, 4, as(Faction::seal)).empty());
    TF_CHECK(network.route(3, 4, as(Faction::seal)).empty());
    TF_CHECK(!network.route(4, 7, as(Faction::seal)).empty());
    TF_CHECK(!network.route(4, 7, as(Faction::veil)).empty());
    TF_CHECK(!network.route(6, 4, as(Faction::veil)).empty());
}
