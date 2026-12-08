// S1-S4, S6: zones in data, zone_at, PvP (B7), rest areas, zone changes,
// exploration and teleports.
#include "game/systems/s17_zones/tests/zones_fixture.hpp"

using namespace tf;
using namespace tf::test;
using namespace tf::test::s17;

TF_TEST(zones_data_has_eight_starter_zones_on_one_continent_c5) {
    ZonesWorld zw;
    TF_CHECK(zw.tw.installed_ok());
    std::set<std::uint8_t> races;
    for (const auto& poi : zw.zones().data().fallback_pois) {
        if (poi.kind != PoiKind::start_location) continue;
        const ZoneInfo* zone = zw.zones().zone_at(pos(poi.x, poi.y, poi.map_id));
        TF_CHECK(zone != nullptr);
        if (!zone) continue;
        const auto* def = zw.zones().data().find(zone->zone_id);
        TF_CHECK(def && def->kind == zones::ZoneKind::starter && def->race_id == poi.race_id);
        TF_CHECK(zone->sanctuary);
        TF_CHECK_EQ(poi.map_id, 0u);  // a single continent
        races.insert(poi.race_id);
    }
    TF_CHECK_EQ(races.size(), 8u);
}

TF_TEST(zones_data_rejects_inconsistent_files) {
    nlohmann::json zones = {{"zones", nlohmann::json::array()}};
    nlohmann::json travel = nlohmann::json::object();
    std::string error;
    TF_CHECK(!zones::parse_zone_data(zones, travel, error).has_value());
    TF_CHECK(!error.empty());
}

TF_TEST(zones_zone_at_falls_back_to_rectangles_without_regions) {
    ZonesWorld zw;  // the core's flat terrain: region_id 0 everywhere
    auto& z = zw.zones();
    TF_CHECK_EQ(z.zone_at(pos(10, 10))->zone_id, 1u);       // Campos del Desembarco
    TF_CHECK_EQ(z.zone_at(pos(320, 128))->zone_id, 11u);    // Puerto Borondón
    TF_CHECK_EQ(z.zone_at(pos(500, 500))->zone_id, 20u);    // Sello leveled
    TF_CHECK_EQ(z.zone_at(pos(700, 500))->zone_id, 30u);    // contested
    TF_CHECK_EQ(z.zone_at(pos(255.99f, 0))->zone_id, 1u);   // case 10: the border belongs to one side only
    TF_CHECK_EQ(z.zone_at(pos(256.0f, 0))->zone_id, 11u);
    TF_CHECK(z.zone_at(pos(5000, 5000)) == nullptr);
    TF_CHECK(z.zone_at(pos(10, 10, 9)) == nullptr);        // other map
    TF_CHECK_EQ(z.region_at(pos(10, 10)), 1u);             // the zone is the exploration unit meanwhile
}

TF_TEST(zones_zone_at_maps_terrain_regions_to_zones) {
    ZonesWorld zw;
    auto terrain = std::make_shared<FakeTerrain>();
    PointOfInterest capital;
    capital.poi_id = 50;
    capital.kind = PoiKind::capital;
    capital.x = 150;  // region 2
    capital.y = 10;
    capital.region_id = 2;
    capital.faction = Faction::seal;
    capital.race_id = 2;
    PointOfInterest start = capital;
    start.poi_id = 51;
    start.kind = PoiKind::start_location;
    start.x = 50;  // region 1
    start.region_id = 1;
    start.race_id = 3;
    terrain->pois = {capital, start};
    zw.tw.world().services().provide<ITerrain>(terrain);

    auto& z = zw.zones();
    TF_CHECK_EQ(z.zone_at(pos(20, 900))->zone_id, 3u);    // region 1 has the elves' start location
    TF_CHECK_EQ(z.zone_at(pos(120, 0))->zone_id, 12u);    // region 2 has the dwarves' capital (Hondaveta)
    TF_CHECK_EQ(z.zone_at(pos(250, 0))->zone_id, 20u);    // region 3: Sello -> its leveled zone
    TF_CHECK_EQ(z.zone_at(pos(550, 0))->zone_id, 30u);    // region 6: contested
    TF_CHECK_EQ(z.zone_at(pos(950, 0))->zone_id, 21u);    // region 10: Velo
    TF_CHECK(z.zone_at(pos(5000, 0)) == nullptr);  // unknown region and no rectangle
    TF_CHECK_EQ(z.region_at(pos(550, 0)), 6u);

    z.map_region_to_zone(6, 13);  // 22 (or a GM) forces a region
    TF_CHECK_EQ(z.zone_at(pos(550, 0))->zone_id, 13u);
    TF_CHECK(z.is_rest_area(pos(150, 20)));    // within 24 tiles of the capital
    TF_CHECK(!z.is_rest_area(pos(150, 60)));
}

TF_TEST(zones_pvp_only_in_contested_zones_from_level_10_b7) {
    ZonesWorld zw;
    auto a = zw.tw.connect();
    auto b = zw.tw.connect();
    Player& seal = zw.player(a, "Sello", pos(700, 500), 10, Faction::seal);
    Player& veil = zw.player(b, "Velo", pos(710, 500), 10, Faction::veil, 5);
    auto& z = zw.zones();
    TF_CHECK(z.pvp_allowed(seal, veil));
    TF_CHECK(z.pvp_allowed(veil, seal));

    veil.level = 9;
    TF_CHECK(!z.pvp_allowed(seal, veil));  // below level 10
    veil.level = 30;
    veil.position = pos(500, 500);          // Sello territory: safe for everyone
    TF_CHECK(!z.pvp_allowed(seal, veil));
    veil.position = pos(1000, 500);         // Velo territory: safe in its own land
    TF_CHECK(!z.pvp_allowed(seal, veil));
    veil.position = pos(710, 500);
    seal.position = pos(630, 500);          // attacker outside the contested zone
    TF_CHECK(!z.pvp_allowed(seal, veil));
    seal.position = pos(700, 500);
    veil.faction = Faction::seal;           // same faction: never
    TF_CHECK(!z.pvp_allowed(seal, veil));
}

TF_TEST(zones_rest_areas_are_capitals_and_start_inns) {
    ZonesWorld zw;
    auto& z = zw.zones();
    TF_CHECK(z.is_rest_area(pos(320, 128)));       // Puerto Borondón
    TF_CHECK(z.is_rest_area(pos(340, 140)));       // within 24 tiles
    TF_CHECK(z.is_rest_area(pos(130, 130)));       // inn of a start location (8 tiles)
    TF_CHECK(!z.is_rest_area(pos(128, 140)));      // 12 tiles away
    TF_CHECK(!z.is_rest_area(pos(700, 500)));      // contested wilderness
}

TF_TEST(zones_zone_change_publishes_event_sends_packet_and_discovers_once) {
    ZonesWorld zw;
    auto client = zw.tw.connect();
    Player& p = zw.player(client, "Aldara", pos(128, 128));
    std::vector<ZoneChanged> changes;
    std::vector<RegionDiscovered> discoveries;
    zw.tw.world().events().subscribe<ZoneChanged>([&](const ZoneChanged& e) { changes.push_back(e); });
    zw.tw.world().events().subscribe<RegionDiscovered>([&](const RegionDiscovered& e) { discoveries.push_back(e); });

    zw.tw.world().events().publish(PlayerEnteredWorld{p.guid(), true});
    TF_CHECK_EQ(changes.size(), 1u);
    TF_CHECK_EQ(changes[0].new_zone, 1u);
    auto entered = client.expect(Opcode::SMSG_ZONE_CHANGED);
    TF_CHECK(entered.has_value());
    TF_CHECK_EQ(discoveries.size(), 1u);
    TF_CHECK(client.expect(Opcode::SMSG_EXPLORATION).has_value());

    // Walk (21 publishes EntityMoved) into the Sello leveled zone.
    const Position from = p.position;
    p.position = pos(500, 500);
    zw.tw.world().events().publish(EntityMoved{p.guid(), from, p.position});
    TF_CHECK_EQ(changes.size(), 2u);
    TF_CHECK_EQ(changes[1].old_zone, 1u);
    TF_CHECK_EQ(changes[1].new_zone, 20u);
    auto changed = client.expect(Opcode::SMSG_ZONE_CHANGED);
    TF_CHECK(changed.has_value());
    if (changed) {
        auto b = body(*changed);
        TF_CHECK_EQ(b.read_u32().value_or(0), 20u);
        TF_CHECK_EQ(b.read_string().value_or(""), std::string("Marcas del Concilio"));
        TF_CHECK_EQ(b.read_u8().value_or(0), 10);
        TF_CHECK_EQ(b.read_u8().value_or(0), 30);
        TF_CHECK_EQ(b.read_u8().value_or(9), 1);  // owner: Sello
    }
    TF_CHECK_EQ(discoveries.size(), 2u);
    TF_CHECK_EQ(discoveries[1].region_id, 20u);
    TF_CHECK(client.expect(Opcode::SMSG_EXPLORATION).has_value());
    TF_CHECK_EQ(discoveries[1].region_level, 20);  // middle of 10-30
    TF_CHECK(zw.zones().region_discovered(p, 20));
    TF_CHECK(!zw.zones().region_discovered(p, 30));

    // Moving inside the same zone or back to a known one: nothing new.
    zw.tw.world().events().publish(EntityMoved{p.guid(), p.position, pos(510, 500)});
    p.position = pos(100, 100);
    zw.tw.world().events().publish(EntityMoved{p.guid(), pos(510, 500), p.position});
    TF_CHECK_EQ(changes.size(), 3u);
    TF_CHECK_EQ(discoveries.size(), 2u);
    TF_CHECK_EQ(client.count(Opcode::SMSG_EXPLORATION), 0u);

    // The discovery is saved at once (character_exploration of 04).
    auto rows = zw.tw.characters_db().prepare("SELECT COUNT(*) FROM character_exploration WHERE guid = ?1");
    rows.bind(1, static_cast<std::int64_t>(p.guid().counter()));
    rows.step();
    TF_CHECK_EQ(rows.column_int(0), 2);
}

TF_TEST(zones_exploration_uses_terrain_regions_and_their_level) {
    ZonesWorld zw;
    zw.tw.world().services().provide<ITerrain>(std::make_shared<FakeTerrain>());
    auto client = zw.tw.connect();
    Player& p = zw.player(client, "Bran", pos(450, 0));
    std::vector<RegionDiscovered> discoveries;
    zw.tw.world().events().subscribe<RegionDiscovered>([&](const RegionDiscovered& e) { discoveries.push_back(e); });
    zw.zones().teleport(p, pos(560, 0));  // region 6
    TF_CHECK_EQ(discoveries.size(), 1u);
    if (!discoveries.empty()) {
        TF_CHECK_EQ(discoveries[0].region_id, 6u);
        TF_CHECK_EQ(discoveries[0].region_level, 18);  // RegionInfo::level of 22
    }
}

TF_TEST(zones_teleport_publishes_entity_moved_once_and_sends_new_position) {
    ZonesWorld zw;
    auto client = zw.tw.connect();
    Player& p = zw.player(client, "Aldara", pos(128, 128));
    int moved = 0;
    zw.tw.world().events().subscribe<EntityMoved>([&](const EntityMoved& e) {
        if (e.entity == p.guid()) ++moved;
    });
    TF_CHECK(zw.zones().teleport(p, pos(700, 400)));
    TF_CHECK_EQ(moved, 1);
    TF_CHECK_EQ(p.position.x, 700.0f);
    auto teleport = client.expect(Opcode::SMSG_TELEPORT);
    TF_CHECK(teleport.has_value());
    if (teleport) {
        auto b = body(*teleport);
        TF_CHECK_EQ(b.read_u32().value_or(9), 0u);
        TF_CHECK_EQ(b.read_f32().value_or(0), 700.0f);
        TF_CHECK_EQ(b.read_f32().value_or(0), 400.0f);
        b.read_u8();
        TF_CHECK(b.read_u8().value_or(9) == static_cast<std::uint8_t>(TeleportCause::TELEPORT_SERVER));
    }
}

TF_TEST(zones_teleport_through_21_relocate_publishes_entity_moved_once) {
    TestWorld tw({"s17_zones", "s21_movement"});
    TF_CHECK(tw.installed_ok());
    auto client = tw.connect();
    PlayerSpec spec;
    spec.position = pos(128, 128);
    Player& p = tw.spawn_player(client, spec);
    tw.world().events().publish(PlayerEnteredWorld{p.guid(), false});
    int moved = 0;
    tw.world().events().subscribe<EntityMoved>([&](const EntityMoved& e) {
        if (e.entity == p.guid()) ++moved;
    });
    auto* zones = tw.world().services().get<IZones>();
    TF_CHECK(zones->teleport(p, pos(700, 400)));
    TF_CHECK_EQ(moved, 1);
    TF_CHECK_EQ(p.position.x, 700.0f);
    TF_CHECK_EQ(zones->zone_at(p.position)->zone_id, 30u);
}
