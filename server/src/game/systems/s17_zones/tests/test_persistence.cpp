// S8: discovered regions, bind point, hearth cooldown, known post houses and
// the last zone survive a save and a load through the character store.
#include "game/systems/s17_zones/tests/zones_fixture.hpp"

using namespace tf;
using namespace tf::test;
using namespace tf::test::s17;
using std::chrono::milliseconds;

TF_TEST(zones_persistence_saves_and_loads_everything) {
    ZonesWorld zw;
    auto client = zw.tw.connect();
    Player& p = zw.player(client, "Aldara", pos(128, 128));
    Creature& innkeeper = zw.npc(pos(131, 128), NpcFlag::innkeeper);
    Creature& master = zw.npc(pos(130, 130), NpcFlag::flight_master);
    zw.tw.world().events().publish(PlayerEnteredWorld{p.guid(), true});
    client.send(Opcode::CMSG_BINDER_ACTIVATE, [&](ByteBuffer& b) { b.write_u64(innkeeper.guid().raw); });
    client.send(Opcode::CMSG_TAXI_NODES, [&](ByteBuffer& b) { b.write_u64(master.guid().raw); });
    zw.tw.tick();
    zw.zones().teleport(p, pos(500, 500));  // zone 20, region discovered
    client.send(Opcode::CMSG_USE_HEARTHSTONE);
    zw.tw.advance(milliseconds(10200));     // back at the inn, cooldown running

    bool saved = false;
    zw.tw.world().characters().save(p, [&](bool ok) { saved = ok; });
    TF_CHECK(saved);
    const ObjectGuid guid = p.guid();
    zw.tw.world().remove_player(guid);

    std::vector<CharacterPart::Apply> applies;
    zw.tw.world().characters().load(guid, [&](bool ok, std::vector<CharacterPart::Apply> a) {
        TF_CHECK(ok);
        applies = std::move(a);
    });
    auto again = zw.tw.connect();
    auto fresh = std::make_unique<Player>(guid);
    fresh->session_id = again.session().id();
    fresh->race_id = 1;
    fresh->faction = Faction::seal;
    Player& back = zw.tw.world().add_player(std::move(fresh));
    for (auto& apply : applies) apply(back);

    const auto* state = back.get<zones::ZoneState>();
    TF_CHECK(state != nullptr);
    if (!state) return;
    TF_CHECK_EQ(state->zone_id, 1u);
    TF_CHECK(state->discovered.contains(1u));
    TF_CHECK(state->discovered.contains(20u));
    TF_CHECK(state->taxi_nodes.contains(1u));
    TF_CHECK(state->bind.has_value());
    if (state->bind) TF_CHECK_EQ(state->bind->position.x, 131.0f);
    TF_CHECK(state->hearth_ready_at > zw.zones().now_s() + 1700);
    TF_CHECK(zw.zones().region_discovered(back, 20));
}

TF_TEST(zones_persistence_erase_removes_own_rows) {
    ZonesWorld zw;
    auto client = zw.tw.connect();
    Player& p = zw.player(client, "Aldara", pos(128, 128));
    zw.tw.world().events().publish(PlayerEnteredWorld{p.guid(), true});
    zw.tw.world().characters().save(p);
    zw.tw.world().characters().erase(p.guid());
    auto rows = zw.tw.characters_db().prepare("SELECT COUNT(*) FROM character_homebind WHERE guid = ?1");
    rows.bind(1, static_cast<std::int64_t>(p.guid().counter()));
    rows.step();
    TF_CHECK_EQ(rows.column_int(0), 0);
}
