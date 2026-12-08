// What 03 sends to the client (R16, R18) and what it saves (R17, case 15).
#include "common/metrics.hpp"
#include "game/core/game_events.hpp"
#include "game/systems/s03_stats/tests/s03_fakes.hpp"
#include "game/systems/s03_stats/unit_stats.hpp"
#include "tests/support/test_world.hpp"
#include "tests/tf_test.hpp"

using namespace tf;
using namespace tf::s03::test;
using namespace std::chrono_literals;

namespace {

IUnitStats& stats_of(test::TestWorld& tw) { return *tw.world().services().get<IUnitStats>(); }

struct HealthPacket {
    std::uint64_t guid = 0;
    std::uint32_t health = 0, max_health = 0;
    std::uint8_t power_type = 0;
    std::uint32_t power = 0, max_power = 0;
    std::uint8_t secondary = 0;
};

HealthPacket read_health(Packet& p) {
    HealthPacket h;
    h.guid = p.payload.read_u64().value_or(0);
    h.health = p.payload.read_u32().value_or(0);
    h.max_health = p.payload.read_u32().value_or(0);
    h.power_type = p.payload.read_u8().value_or(0);
    h.power = p.payload.read_u32().value_or(0);
    h.max_power = p.payload.read_u32().value_or(0);
    h.secondary = p.payload.read_u8().value_or(0);
    return h;
}

// Loads the character parts like 02 does on login and applies them.
void load_like_login(test::TestWorld& tw, Player& player) {
    tw.world().characters().load(player.guid(), [&](bool ok, std::vector<CharacterPart::Apply> applies) {
        if (!ok) throw std::runtime_error("load failed");
        for (auto& apply : applies) apply(player);
    });
    tw.world().events().publish(PlayerEnteredWorld{player.guid(), false});
}

}  // namespace

TF_TEST(s03_packets_health_sent_on_change_and_regen_at_most_every_2s) {
    test::TestWorld tw({"s03_stats"});
    auto client = tw.connect();
    auto& rogue = tw.spawn_player(client, {.class_id = 4});
    tw.tick();
    auto first = client.expect(Opcode::SMSG_UNIT_HEALTH);
    TF_CHECK(first.has_value());
    if (first) {
        const auto h = read_health(*first);
        TF_CHECK_EQ(h.guid, rogue.guid().raw);
        TF_CHECK_EQ(h.health, h.max_health);
        TF_CHECK_EQ(int(h.power_type), int(PowerType::energy));
        TF_CHECK_EQ(h.power, 100u);
    }
    client.take_received();
    tw.tick();
    TF_CHECK_EQ(client.count(Opcode::SMSG_UNIT_HEALTH), 0u);  // nothing changed

    auto& stats = stats_of(tw);
    stats.modify_power(rogue, -60);  // spending goes out in the same tick
    tw.tick();
    auto spent = client.expect(Opcode::SMSG_UNIT_HEALTH);
    TF_CHECK(spent.has_value());
    if (spent) TF_CHECK_EQ(read_health(*spent).power, 40u);
    tw.advance(1900ms);  // energy keeps coming back, but regeneration waits for 2 s
    TF_CHECK_EQ(client.count(Opcode::SMSG_UNIT_HEALTH), 0u);
    tw.advance(100ms);
    TF_CHECK_EQ(client.count(Opcode::SMSG_UNIT_HEALTH), 1u);
}

TF_TEST(s03_packets_nearby_players_see_health_changes) {
    test::TestWorld tw({"s03_stats"});
    auto c1 = tw.connect();
    auto& a = tw.spawn_player(c1, {.name = "Aldara"});
    auto c2 = tw.connect();
    tw.spawn_player(c2, {.name = "Bran"});
    tw.tick();
    c2.take_received();
    stats_of(tw).modify_health(a, -10);
    tw.tick();
    auto seen = c2.expect(Opcode::SMSG_UNIT_HEALTH);
    TF_CHECK(seen.has_value());
    if (seen) {
        const auto h = read_health(*seen);
        TF_CHECK_EQ(h.guid, a.guid().raw);
        TF_CHECK_EQ(h.health, 90u);
    }
}

TF_TEST(s03_packets_stats_on_enter_world_and_on_request) {
    test::TestWorld tw({"s03_stats"});
    auto client = tw.connect();
    auto& warrior = tw.spawn_player(client);
    tw.world().events().publish(PlayerEnteredWorld{warrior.guid(), true});
    auto sheet = client.expect(Opcode::SMSG_UNIT_STATS);
    TF_CHECK(sheet.has_value());
    if (sheet) {
        auto& b = sheet->payload;
        TF_CHECK_EQ(int(b.read_u8().value_or(0)), int(PowerType::rage));
        TF_CHECK_EQ(int(b.read_u8().value_or(9)), 0);
        TF_CHECK_EQ(int(b.read_u8().value_or(0)), 5);  // five primaries
        TF_CHECK_EQ(b.read_u32().value_or(0), 23u);    // Strength base
        TF_CHECK_EQ(b.read_u32().value_or(0), 23u);    // Strength total
        for (int i = 0; i < 8; ++i) b.read_u32();      // Agility .. Spirit
        TF_CHECK_EQ(b.read_u32().value_or(0), 100u);   // max health
        TF_CHECK_EQ(b.read_u32().value_or(0), 100u);   // max rage
        TF_CHECK_EQ(b.read_u32().value_or(0), 40u);    // armor
    }
    client.send(Opcode::CMSG_REQUEST_STATS);
    client.send(Opcode::CMSG_REQUEST_STATS);  // second one inside 1 s: ignored
    tw.tick();
    TF_CHECK_EQ(client.count(Opcode::SMSG_UNIT_STATS), 1u);
    tw.advance(1000ms);
    client.take_received();
    client.send(Opcode::CMSG_REQUEST_STATS);
    tw.tick();
    TF_CHECK_EQ(client.count(Opcode::SMSG_UNIT_STATS), 1u);
}

// Case 15: back after an hour with 10 % health: full health, rage 0, energy max.
TF_TEST(s03_persistence_offline_regeneration_on_return) {
    test::TestWorld tw({"s03_stats"});
    auto client = tw.connect();
    auto& warrior = tw.spawn_player(client);
    auto& stats = stats_of(tw);
    stats.set_health(warrior, 10);
    stats.modify_power(warrior, 50);
    bool saved = false;
    tw.world().characters().save(warrior, [&](bool ok) { saved = ok; });
    TF_CHECK(saved);
    auto row = tw.characters_db().prepare("SELECT health, power FROM character_stats WHERE guid = ?1");
    row.bind(1, static_cast<std::int64_t>(warrior.guid().counter()));
    TF_CHECK(row.step());
    TF_CHECK_EQ(row.column_int(0), 10);
    TF_CHECK_EQ(row.column_int(1), 50);

    // Reconnect at once: almost nothing regenerated.
    warrior.remove<s03::StatsState>();
    load_like_login(tw, warrior);
    TF_CHECK_EQ(stats.health(warrior), 10u);
    TF_CHECK_EQ(stats.power(warrior), 0u);  // rage is 0 on login

    // An hour later: full.
    tw.characters_db().exec("UPDATE character_stats SET saved_at = saved_at - 3600");
    warrior.remove<s03::StatsState>();
    load_like_login(tw, warrior);
    TF_CHECK_EQ(stats.health(warrior), 100u);
    tw.world().characters().erase(warrior.guid());
    auto gone = tw.characters_db().prepare("SELECT COUNT(*) FROM character_stats");
    gone.step();
    TF_CHECK_EQ(gone.column_int(0), 0);
}

TF_TEST(s03_persistence_energy_full_and_mana_kept_on_login) {
    test::TestWorld tw({"s03_stats"});
    auto c1 = tw.connect();
    auto& rogue = tw.spawn_player(c1, {.name = "Rogue", .class_id = 4});
    auto c2 = tw.connect();
    auto& mage = tw.spawn_player(c2, {.name = "Mage", .class_id = 7});
    auto& stats = stats_of(tw);
    stats.modify_power(rogue, -80);
    stats.modify_power(mage, -100);
    tw.world().characters().save(rogue);
    tw.world().characters().save(mage);
    rogue.remove<s03::StatsState>();
    mage.remove<s03::StatsState>();
    load_like_login(tw, rogue);
    load_like_login(tw, mage);
    TF_CHECK_EQ(stats.power(rogue), 100u);
    TF_CHECK_EQ(stats.power(mage), stats.max_power(mage) - 100u);
}

TF_TEST(s03_metrics_recalc_and_spend_counters) {
    test::TestWorld tw({"s03_stats"});
    auto client = tw.connect();
    auto& mage = tw.spawn_player(client, {.class_id = 7});
    auto& stats = stats_of(tw);
    const auto recalcs = metrics().counter("stats_recalc_total.login");
    const auto spent = metrics().counter("power_spent_total.mana");
    tw.world().events().publish(PlayerEnteredWorld{mage.guid(), true});
    stats.modify_power(mage, -30);
    TF_CHECK_EQ(metrics().counter("stats_recalc_total.login"), recalcs + 1);
    TF_CHECK_EQ(metrics().counter("power_spent_total.mana"), spent + 30);
}
