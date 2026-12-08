// S5-S7: insignia de hogar (bind, cast, interruptions, cooldown) and casas de postas.
#include "game/systems/s17_zones/tests/zones_fixture.hpp"

using namespace tf;
using namespace tf::test;
using namespace tf::test::s17;
using std::chrono::milliseconds;

namespace {

HearthstoneResult hearth_result(FakeClient& client, std::uint32_t* seconds = nullptr) {
    auto packet = client.expect(Opcode::SMSG_HEARTHSTONE_RESULT);
    if (!packet) return static_cast<HearthstoneResult>(0xFF);
    auto b = body(*packet);
    const auto result = static_cast<HearthstoneResult>(b.read_u8().value_or(0xFF));
    if (seconds) *seconds = b.read_u32().value_or(0);
    return result;
}

void use_hearth(ZonesWorld& zw, FakeClient& client) {
    client.send(Opcode::CMSG_USE_HEARTHSTONE);
    zw.tw.tick();
}

void write_guid(ByteBuffer& b, const Entity& e) { b.write_u64(e.guid().raw); }

struct TaxiReply {
    TaxiResult result = static_cast<TaxiResult>(0xFF);
    std::uint32_t dest = 0, duration = 0;
};

TaxiReply taxi_result(FakeClient& client) {
    TaxiReply reply;
    if (auto packet = client.expect(Opcode::SMSG_TAXI_RESULT)) {
        auto b = body(*packet);
        reply.result = static_cast<TaxiResult>(b.read_u8().value_or(0xFF));
        reply.dest = b.read_u32().value_or(0);
        reply.duration = b.read_u32().value_or(0);
    }
    return reply;
}

void activate_taxi(ZonesWorld& zw, FakeClient& client, const Creature& master, std::uint32_t dest) {
    client.send(Opcode::CMSG_ACTIVATE_TAXI, [&](ByteBuffer& b) {
        write_guid(b, master);
        b.write_u32(dest);
    });
    zw.tw.tick();
}

void taxi_hello(ZonesWorld& zw, FakeClient& client, const Creature& master) {
    client.send(Opcode::CMSG_TAXI_NODES, [&](ByteBuffer& b) { write_guid(b, master); });
    zw.tw.tick();
}

}  // namespace

TF_TEST(zones_hearth_bind_cast_teleport_and_cooldown_case_3) {
    ZonesWorld zw;
    auto client = zw.tw.connect();
    Player& p = zw.player(client, "Aldara", pos(128, 128));
    Creature& innkeeper = zw.npc(pos(131, 128), NpcFlag::innkeeper);

    client.send(Opcode::CMSG_BINDER_ACTIVATE, [&](ByteBuffer& b) { write_guid(b, innkeeper); });
    zw.tw.tick();
    auto bound = client.expect(Opcode::SMSG_BIND_POINT);
    TF_CHECK(bound.has_value());
    if (bound) {
        auto b = body(*bound);
        TF_CHECK_EQ(b.read_u32().value_or(0), 1u);
        TF_CHECK_EQ(b.read_string().value_or(""), std::string("Campos del Desembarco"));
    }

    zw.zones().teleport(p, pos(700, 400));
    client.take_received();
    use_hearth(zw, client);
    std::uint32_t seconds = 0;
    TF_CHECK(hearth_result(client, &seconds) == HearthstoneResult::HEARTH_CASTING);
    TF_CHECK_EQ(seconds, 10u);

    zw.tw.advance(milliseconds(9800));
    TF_CHECK_EQ(p.position.x, 700.0f);  // still casting
    zw.tw.advance(milliseconds(300));
    TF_CHECK_EQ(p.position.x, 131.0f);  // at the innkeeper
    TF_CHECK_EQ(p.position.y, 128.0f);
    auto teleport = client.expect(Opcode::SMSG_TELEPORT);
    TF_CHECK(teleport.has_value());
    if (teleport) {
        auto b = body(*teleport);
        b.read_u32();
        b.read_f32();
        b.read_f32();
        b.read_u8();
        TF_CHECK(b.read_u8().value_or(9) == static_cast<std::uint8_t>(TeleportCause::TELEPORT_HEARTHSTONE));
    }
    TF_CHECK(hearth_result(client) == HearthstoneResult::HEARTH_DONE);

    zw.tw.advance(milliseconds(29 * 60 * 1000), milliseconds(1000));
    use_hearth(zw, client);
    TF_CHECK(hearth_result(client, &seconds) == HearthstoneResult::HEARTH_COOLDOWN);
    TF_CHECK(seconds > 0u && seconds <= 60u);

    zw.tw.advance(milliseconds(61 * 1000), milliseconds(1000));
    use_hearth(zw, client);
    TF_CHECK(hearth_result(client) == HearthstoneResult::HEARTH_CASTING);
}

TF_TEST(zones_hearth_interrupted_by_damage_movement_and_blocked_in_combat_case_18) {
    ZonesWorld zw;
    auto client = zw.tw.connect();
    Player& p = zw.player(client, "Aldara", pos(700, 400));

    use_hearth(zw, client);
    TF_CHECK(hearth_result(client) == HearthstoneResult::HEARTH_CASTING);
    zw.tw.advance(milliseconds(9000));
    zw.tw.world().events().publish(DamageDealt{ObjectGuid{}, p.guid(), 5, DamageSchool::physical, 0, false});
    TF_CHECK(hearth_result(client) == HearthstoneResult::HEARTH_INTERRUPTED);
    zw.tw.advance(milliseconds(2000));
    TF_CHECK_EQ(p.position.x, 700.0f);  // no teleport

    use_hearth(zw, client);  // the cooldown was not spent
    TF_CHECK(hearth_result(client) == HearthstoneResult::HEARTH_CASTING);
    const Position from = p.position;
    p.position = pos(701, 400);
    zw.tw.world().events().publish(EntityMoved{p.guid(), from, p.position});
    TF_CHECK(hearth_result(client) == HearthstoneResult::HEARTH_INTERRUPTED);

    zw.combat->fighting.insert(p.guid().raw);
    use_hearth(zw, client);
    TF_CHECK(hearth_result(client) == HearthstoneResult::HEARTH_NOT_ALLOWED);
    zw.combat->fighting.clear();
    use_hearth(zw, client);
    TF_CHECK(hearth_result(client) == HearthstoneResult::HEARTH_CASTING);
    zw.tw.world().events().publish(EnteredCombat{p.guid()});
    TF_CHECK(hearth_result(client) == HearthstoneResult::HEARTH_INTERRUPTED);
}

TF_TEST(zones_hearth_defaults_to_the_start_location_of_the_race_r17) {
    ZonesWorld zw;
    auto client = zw.tw.connect();
    Player& p = zw.player(client, "Grum", pos(700, 400), 12, Faction::veil, 5);  // orc
    use_hearth(zw, client);
    zw.tw.advance(milliseconds(10100));
    TF_CHECK_EQ(p.position.x, 1408.0f);  // start location of the orcs (fallback data)
    TF_CHECK_EQ(p.position.y, 128.0f);
    TF_CHECK_EQ(zw.zones().zone_at(p.position)->zone_id, 5u);
}

TF_TEST(zones_binder_needs_an_innkeeper_in_range_and_gossip_binds) {
    ZonesWorld zw;
    auto client = zw.tw.connect();
    Player& p = zw.player(client, "Aldara", pos(128, 128));
    Creature& far_innkeeper = zw.npc(pos(150, 128), NpcFlag::innkeeper);
    Creature& vendor = zw.npc(pos(129, 128), NpcFlag::vendor);
    for (Creature* npc : {&far_innkeeper, &vendor}) {
        client.send(Opcode::CMSG_BINDER_ACTIVATE, [&](ByteBuffer& b) { write_guid(b, *npc); });
        zw.tw.tick();
    }
    TF_CHECK_EQ(client.count(Opcode::SMSG_BIND_POINT), 0u);

    // 08 validated the menu option: bind directly.
    zw.tw.world().events().publish(GossipOptionSelected{
        p.guid(), far_innkeeper.guid(), static_cast<std::uint8_t>(GossipAction::GOSSIP_ACTION_BIND_HOME)});
    TF_CHECK(client.expect(Opcode::SMSG_BIND_POINT).has_value());
    TF_CHECK_EQ(zw.zones().bind_point(p).position.x, 150.0f);
}

TF_TEST(zones_taxi_network_joins_starts_capitals_and_breaches) {
    ZonesWorld zw;
    const auto& network = zw.zones().taxi(0);
    TF_CHECK_EQ(network.nodes().size(), 17u);  // 8 starts + 8 capitals + 1 breach
    TF_CHECK_EQ(network.node(1)->name, std::string("Postas de Campos del Desembarco"));
    auto everything = [](const zones::TaxiNode&) { return true; };
    TF_CHECK_EQ(network.route(1, 11, everything).size(), 2u);        // start -> its capital
    TF_CHECK(!network.route(1, 14, everything).empty());            // capitals of a faction are joined
    TF_CHECK(!network.route(1, 5, everything).empty());             // across the breach
    auto seal_only = [](const zones::TaxiNode& n) { return n.faction != Faction::veil; };
    TF_CHECK(network.route(1, 5, seal_only).empty());
}

TF_TEST(zones_taxi_discover_list_pay_travel_and_arrive_case_4) {
    ZonesWorld zw;
    auto client = zw.tw.connect();
    Player& p = zw.player(client, "Aldara", pos(129, 129));
    zw.money->wallet[p.guid().raw] = 1000;
    Creature& start_master = zw.npc(pos(130, 130), NpcFlag::flight_master);
    Creature& capital_master = zw.npc(pos(322, 130), NpcFlag::flight_master);

    taxi_hello(zw, client, start_master);
    TF_CHECK(client.expect(Opcode::SMSG_TAXI_NODE_DISCOVERED).has_value());
    auto first = client.expect(Opcode::SMSG_TAXI_NODES);
    TF_CHECK(first.has_value());
    if (first) {
        auto b = body(*first);
        TF_CHECK_EQ(b.read_u32().value_or(0), 1u);
        TF_CHECK_EQ(b.read_u8().value_or(9), 0);  // nothing else known yet
    }

    zw.zones().teleport(p, pos(321, 129));
    taxi_hello(zw, client, capital_master);
    auto list = client.expect(Opcode::SMSG_TAXI_NODES);
    TF_CHECK(list.has_value());
    if (list) {
        auto b = body(*list);
        TF_CHECK_EQ(b.read_u32().value_or(0), 11u);
        TF_CHECK_EQ(b.read_u8().value_or(0), 1);
        TF_CHECK_EQ(b.read_u32().value_or(0), 1u);
        b.read_string();
        TF_CHECK_EQ(b.read_u32().value_or(0), 384u);  // 192 tiles x 2 copper
        TF_CHECK_EQ(b.read_u32().value_or(0), 16u);   // 192 tiles at 12 tiles/s
    }

    activate_taxi(zw, client, capital_master, 1);
    const auto reply = taxi_result(client);
    TF_CHECK(reply.result == TaxiResult::TAXI_OK);
    TF_CHECK_EQ(reply.duration, 16u);
    TF_CHECK_EQ(zw.money->wallet[p.guid().raw], 616u);
    TF_CHECK(zw.zones().is_traveling(p));

    zw.tw.advance(milliseconds(8000));
    TF_CHECK(p.position.x < 320.0f && p.position.x > 128.0f);  // on the way, moved by the server
    TF_CHECK(zw.zones().is_traveling(p));
    client.take_received();
    use_hearth(zw, client);  // R20: not while travelling
    TF_CHECK(hearth_result(client) == HearthstoneResult::HEARTH_NOT_ALLOWED);

    zw.tw.advance(milliseconds(9000));
    TF_CHECK(!zw.zones().is_traveling(p));
    TF_CHECK_EQ(p.position.x, 128.0f);
    TF_CHECK_EQ(p.position.y, 128.0f);
    auto arrival = client.expect(Opcode::SMSG_TELEPORT);
    TF_CHECK(arrival.has_value());
    if (arrival) {
        auto b = body(*arrival);
        b.read_u32();
        b.read_f32();
        b.read_f32();
        b.read_u8();
        TF_CHECK(b.read_u8().value_or(9) == static_cast<std::uint8_t>(TeleportCause::TELEPORT_TAXI_ARRIVAL));
    }
}

TF_TEST(zones_taxi_rejections_do_not_charge_case_16) {
    ZonesWorld zw;
    auto client = zw.tw.connect();
    Player& p = zw.player(client, "Aldara", pos(129, 129));
    zw.money->wallet[p.guid().raw] = 100;
    Creature& start_master = zw.npc(pos(130, 130), NpcFlag::flight_master);
    Creature& capital_master = zw.npc(pos(322, 130), NpcFlag::flight_master);
    Creature& velo_master = zw.npc(pos(1216, 130), NpcFlag::flight_master);
    Creature& innkeeper = zw.npc(pos(131, 129), NpcFlag::innkeeper);
    taxi_hello(zw, client, start_master);
    zw.zones().teleport(p, pos(1215, 129));
    taxi_hello(zw, client, velo_master);  // Velo post house: not discovered by a Sello character
    TF_CHECK_EQ(client.count(Opcode::SMSG_TAXI_NODE_DISCOVERED), 1u);
    zw.zones().teleport(p, pos(321, 129));
    taxi_hello(zw, client, capital_master);
    client.take_received();

    activate_taxi(zw, client, capital_master, 12);  // never discovered
    TF_CHECK(taxi_result(client).result == TaxiResult::TAXI_UNKNOWN_NODE);
    activate_taxi(zw, client, capital_master, 15);  // the other faction's
    TF_CHECK(taxi_result(client).result == TaxiResult::TAXI_UNKNOWN_NODE);
    activate_taxi(zw, client, capital_master, 1);   // costs 384
    TF_CHECK(taxi_result(client).result == TaxiResult::TAXI_NOT_ENOUGH_MONEY);
    activate_taxi(zw, client, innkeeper, 1);
    TF_CHECK(taxi_result(client).result == TaxiResult::TAXI_NOT_A_MASTER);
    activate_taxi(zw, client, start_master, 11);    // 190 tiles away
    TF_CHECK(taxi_result(client).result == TaxiResult::TAXI_TOO_FAR);
    zw.money->wallet[p.guid().raw] = 1000;
    zw.combat->fighting.insert(p.guid().raw);
    activate_taxi(zw, client, capital_master, 1);
    TF_CHECK(taxi_result(client).result == TaxiResult::TAXI_NOT_ALLOWED);
    TF_CHECK_EQ(zw.money->wallet[p.guid().raw], 1000u);
    TF_CHECK(!zw.zones().is_traveling(p));
}

TF_TEST(zones_taxi_leaving_mid_trip_lands_at_destination_case_5) {
    ZonesWorld zw;
    auto client = zw.tw.connect();
    Player& p = zw.player(client, "Aldara", pos(129, 129));
    zw.money->wallet[p.guid().raw] = 1000;
    Creature& start_master = zw.npc(pos(130, 130), NpcFlag::flight_master);
    Creature& capital_master = zw.npc(pos(322, 130), NpcFlag::flight_master);
    taxi_hello(zw, client, start_master);
    zw.zones().teleport(p, pos(321, 129));
    taxi_hello(zw, client, capital_master);
    activate_taxi(zw, client, capital_master, 1);
    zw.tw.advance(milliseconds(3000));
    TF_CHECK(zw.zones().is_traveling(p));
    zw.tw.world().events().publish(PlayerLeavingWorld{p.guid()});
    TF_CHECK(!zw.zones().is_traveling(p));
    TF_CHECK_EQ(p.position.x, 128.0f);
    TF_CHECK_EQ(p.position.y, 128.0f);
}
