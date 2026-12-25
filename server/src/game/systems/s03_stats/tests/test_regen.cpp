// Regeneration, rage, sitting and secondary points (R9-R14, cases 5-11 and 17).
// Units are initialised at t = 0 (first read), so their 2 s ticks fall on
// t = 2000, 4000, 6000...
#include "common/metrics.hpp"
#include "game/core/game_events.hpp"
#include "game/systems/s03_stats/tests/s03_fakes.hpp"
#include "tests/support/test_world.hpp"
#include "tests/tf_test.hpp"

using namespace tf;
using namespace tf::s03::test;
using namespace std::chrono_literals;

namespace {

IUnitStats& stats_of(test::TestWorld& tw) { return *tw.world().services().get<IUnitStats>(); }

void send_stand(test::FakeClient& client, StandState state) {
    client.send(Opcode::CMSG_STAND_STATE_CHANGE, [&](ByteBuffer& b) { b.write_u8(static_cast<std::uint8_t>(state)); });
}

// Advances until the world clock reaches `t` (ms).
void advance_to(test::TestWorld& tw, std::uint64_t t) {
    if (tw.world().now_ms() < t) tw.advance(std::chrono::milliseconds(t - tw.world().now_ms()));
}

}  // namespace

TF_TEST(s03_regen_health_out_of_combat_only) {
    test::TestWorld tw({"s03_stats"});
    auto combat = provide_fake<FakeCombat, ICombat>(tw.world());
    auto client = tw.connect();
    auto& warrior = tw.spawn_player(client);  // human warrior: 6 + 19 x 0.8 = 21.2 per tick
    auto& stats = stats_of(tw);
    stats.set_health(warrior, 10);
    advance_to(tw, 1950);
    TF_CHECK_EQ(stats.health(warrior), 10u);
    advance_to(tw, 2000);
    TF_CHECK_EQ(stats.health(warrior), 31u);
    combat->fighting = true;
    advance_to(tw, 4000);
    TF_CHECK_EQ(stats.health(warrior), 31u);  // no regeneration in combat
}

// Case 5: the five-second rule.
TF_TEST(s03_regen_mana_five_second_rule) {
    test::TestWorld tw({"s03_stats"});
    auto client = tw.connect();
    auto& priest = tw.spawn_player(client, {.class_id = 5});  // base mana 110, Int 24, Spi 26
    auto& stats = stats_of(tw);
    TF_CHECK_EQ(stats.max_power(priest), 190u);
    stats.modify_power(priest, -100);  // spend at t = 0
    advance_to(tw, 2000);
    TF_CHECK_EQ(stats.power(priest), 92u);  // 2 % of 110 = 2.2 -> 2
    advance_to(tw, 4000);
    TF_CHECK_EQ(stats.power(priest), 94u);
    advance_to(tw, 6000);
    TF_CHECK_EQ(stats.power(priest), 94u + 13u);  // + 26 x 0.25 + sqrt(24) = 13.6 -> 13 total
}

// Cases 6 and 7: rage from auto attacks (weapon speed) and from damage taken.
TF_TEST(s03_rage_from_hits_and_damage_taken) {
    test::TestWorld tw({"s03_stats"});
    auto items = provide_fake<FakeItems, IItems>(tw.world());
    auto inventory = provide_fake<FakeInventory, IInventory>(tw.world());
    UnitStatBonuses axe;
    axe.weapon_speed_ms = 2600;
    items->bonuses[5] = axe;
    inventory->equipped[14] = 5;
    auto client = tw.connect();
    auto& warrior = tw.spawn_player(client);
    auto& stats = stats_of(tw);
    TF_CHECK_EQ(stats.power(warrior), 0u);
    const auto enemy = ObjectGuid::make(GuidType::creature, 99);
    tw.world().events().publish(DamageDealt{warrior.guid(), enemy, 10, DamageSchool::physical, 0, false});
    TF_CHECK_EQ(stats.power(warrior), 7u);
    tw.world().events().publish(DamageDealt{warrior.guid(), enemy, 10, DamageSchool::physical, 0, true});
    TF_CHECK_EQ(stats.power(warrior), 20u);
    tw.world().events().publish(DamageDealt{warrior.guid(), enemy, 10, DamageSchool::fire, 42, false});
    TF_CHECK_EQ(stats.power(warrior), 20u);  // spells do not give rage
    tw.world().events().publish(DamageDealt{enemy, warrior.guid(), 10, DamageSchool::physical, 0, false});
    TF_CHECK_EQ(stats.power(warrior), 25u);  // ceil(50 x 10 / 100)
}

// Case 8: rage decays 2.5 per tick starting 3 s after leaving combat, never below 0.
TF_TEST(s03_rage_decays_out_of_combat) {
    test::TestWorld tw({"s03_stats"});
    auto combat = provide_fake<FakeCombat, ICombat>(tw.world());
    combat->fighting = true;
    auto client = tw.connect();
    auto& warrior = tw.spawn_player(client);
    auto& stats = stats_of(tw);
    stats.modify_power(warrior, 20);
    advance_to(tw, 1000);
    combat->fighting = false;
    tw.world().events().publish(LeftCombat{warrior.guid()});
    advance_to(tw, 2000);
    TF_CHECK_EQ(stats.power(warrior), 20u);  // only 1 s out of combat
    advance_to(tw, 4000);
    TF_CHECK_EQ(stats.power(warrior), 17u);  // 17.5
    advance_to(tw, 6000);
    TF_CHECK_EQ(stats.power(warrior), 15u);
    advance_to(tw, 40000);
    TF_CHECK_EQ(stats.power(warrior), 0u);
}

// Case 9: energy 0 -> 100 in 10 s (monk 9.1 s); focus 0 -> 100 in 20 s.
TF_TEST(s03_regen_energy_and_focus_are_continuous) {
    test::TestWorld tw({"s03_stats"});
    auto c1 = tw.connect();
    auto& rogue = tw.spawn_player(c1, {.name = "Rogue", .class_id = 4});
    auto c2 = tw.connect();
    auto& monk = tw.spawn_player(c2, {.name = "Monk", .class_id = 10});
    auto c3 = tw.connect();
    auto& hunter = tw.spawn_player(c3, {.name = "Hunter", .class_id = 3});
    auto& stats = stats_of(tw);
    stats.modify_power(rogue, -100);
    stats.modify_power(monk, -100);
    stats.modify_power(hunter, -100);
    advance_to(tw, 5000);
    TF_CHECK_EQ(stats.power(rogue), 50u);
    TF_CHECK_EQ(stats.power(hunter), 25u);
    advance_to(tw, 9000);
    TF_CHECK_EQ(stats.power(monk), 99u);
    advance_to(tw, 9100);
    TF_CHECK_EQ(stats.power(monk), 100u);
    TF_CHECK_EQ(stats.power(rogue), 91u);
    advance_to(tw, 10000);
    TF_CHECK_EQ(stats.power(rogue), 100u);
    advance_to(tw, 20000);
    TF_CHECK_EQ(stats.power(hunter), 100u);
}

// Case 10: sitting gives x1.33 only for full ticks.
TF_TEST(s03_regen_sitting_bonus_needs_the_whole_tick) {
    test::TestWorld tw({"s03_stats"});
    auto client = tw.connect();
    auto& warrior = tw.spawn_player(client);
    auto& stats = stats_of(tw);
    stats.set_health(warrior, 10);
    send_stand(client, StandState::STAND_STATE_SIT);
    advance_to(tw, 2000);  // sat at t = 50: no bonus for this tick
    TF_CHECK(stats.is_sitting(warrior));
    TF_CHECK_EQ(stats.health(warrior), 31u);
    advance_to(tw, 4000);  // a whole tick sitting: 21.2 x 1.33 = 28.2
    TF_CHECK_EQ(stats.health(warrior), 59u);
    advance_to(tw, 4950);
    send_stand(client, StandState::STAND_STATE_STAND);
    advance_to(tw, 5000);
    send_stand(client, StandState::STAND_STATE_SIT);
    advance_to(tw, 6000);  // stood up during the tick: no bonus
    TF_CHECK_EQ(stats.health(warrior), 80u);
    stats.stand_up(warrior);
    TF_CHECK(!stats.is_sitting(warrior));
}

// Case 11: sitting in combat is rejected and the client gets its real state back.
TF_TEST(s03_stand_state_sitting_in_combat_is_rejected) {
    test::TestWorld tw({"s03_stats"});
    auto combat = provide_fake<FakeCombat, ICombat>(tw.world());
    combat->fighting = true;
    auto client = tw.connect();
    auto& warrior = tw.spawn_player(client);
    auto& stats = stats_of(tw);
    send_stand(client, StandState::STAND_STATE_SIT);
    tw.tick();
    TF_CHECK(!stats.is_sitting(warrior));
    auto reply = client.expect(Opcode::SMSG_STAND_STATE_UPDATE);
    TF_CHECK(reply.has_value());
    if (reply) {
        TF_CHECK_EQ(reply->payload.read_u64().value_or(0), warrior.guid().raw);
        TF_CHECK_EQ(int(reply->payload.read_u8().value_or(9)), int(StandState::STAND_STATE_STAND));
    }
    // Being hit stands a sitting unit up.
    combat->fighting = false;
    send_stand(client, StandState::STAND_STATE_SIT);
    tw.tick();
    TF_CHECK(stats.is_sitting(warrior));
    tw.world().events().publish(DamageDealt{ObjectGuid::make(GuidType::creature, 1), warrior.guid(), 1, DamageSchool::physical, 0, false});
    TF_CHECK(!stats.is_sitting(warrior));
}

// Case 17: Ventaja is lost 1 point per tick after 10 s out of combat.
TF_TEST(s03_regen_advantage_decays_after_ten_seconds) {
    test::TestWorld tw({"s03_stats"});
    auto client = tw.connect();
    auto& rogue = tw.spawn_player(client, {.class_id = 4});
    auto& stats = stats_of(tw);
    stats.modify_secondary_power(rogue, 3);
    advance_to(tw, 9950);
    TF_CHECK_EQ(stats.secondary_power(rogue), 3u);
    advance_to(tw, 10000);
    TF_CHECK_EQ(stats.secondary_power(rogue), 2u);
    advance_to(tw, 14000);
    TF_CHECK_EQ(stats.secondary_power(rogue), 0u);
    advance_to(tw, 16000);
    TF_CHECK_EQ(stats.secondary_power(rogue), 0u);
}

TF_TEST(s03_regen_creatures_heal_out_of_combat) {
    test::TestWorld tw({"s03_stats"});
    auto& stats = stats_of(tw);
    auto& wolf = add_creature(tw.world(), 10);
    stats.init_creature(wolf, 10, 0);
    stats.set_health(wolf, 12);
    advance_to(tw, 2000);
    TF_CHECK_EQ(stats.health(wolf), 12u + 102u);  // 20 % of 512 per tick
    advance_to(tw, 12000);
    TF_CHECK_EQ(stats.health(wolf), 512u);
    stats.set_health(wolf, 0);
    advance_to(tw, 14000);
    TF_CHECK_EQ(stats.health(wolf), 0u);  // the dead do not regenerate
}

// Only the creatures with something to regenerate or to tell are visited.
TF_TEST(s03_regen_creatures_at_rest_cost_nothing) {
    test::TestWorld tw({"s03_stats"});
    auto& stats = stats_of(tw);
    std::vector<Creature*> wolves;
    for (int i = 0; i < 200; ++i) {
        wolves.push_back(&add_creature(tw.world(), 10));
        stats.init_creature(*wolves.back(), 10, 0);
    }
    tw.tick();
    tw.tick();
    auto visits = [&](int ticks) {
        const auto before = metrics().counter("stats.creatures_visited");
        for (int i = 0; i < ticks; ++i) tw.tick();
        return metrics().counter("stats.creatures_visited") - before;
    };
    TF_CHECK_EQ(visits(20), 0u);
    stats.set_health(*wolves[7], 1);
    TF_CHECK_EQ(visits(20), 20u);
    tw.advance(12s);  // cured by itself, without anybody asking
    TF_CHECK_EQ(visits(20), 0u);
    TF_CHECK_EQ(stats.health(*wolves[7]), stats.max_health(*wolves[7]));
}

// Read on every tick or not read for an hour: the same numbers, tick by tick.
TF_TEST(s03_regen_is_the_same_visited_or_not) {
    test::TestWorld tw({"s03_stats"});
    auto combat = provide_fake<FakeCombat, ICombat>(tw.world());
    auto& stats = stats_of(tw);
    auto& watched = add_creature(tw.world(), 10);
    auto& alone = add_creature(tw.world(), 10);
    stats.init_creature(watched, 10, 0);
    stats.init_creature(alone, 10, 0);
    auto run = [&](std::uint64_t until) {
        while (tw.world().now_ms() < until) {
            tw.tick();
            (void)stats.health(watched);
        }
    };
    run(3'600'500);  // an hour, and half a second out of step
    stats.set_health(watched, 12);
    stats.set_health(alone, 12);
    run(3'601'950);
    TF_CHECK_EQ(stats.health(alone), 12u);
    run(3'602'000);  // its ticks are still the ones of t = 0
    TF_CHECK_EQ(stats.health(alone), 114u);
    TF_CHECK_EQ(stats.health(watched), 114u);
    combat->fighting = true;
    run(3'607'000);
    TF_CHECK_EQ(stats.health(alone), 114u);
    combat->fighting = false;
    for (std::uint64_t t = 3'608'000; t <= 3'620'000; t += 2'000) {
        run(t);
        TF_CHECK_EQ(stats.health(alone), stats.health(watched));
        TF_CHECK_EQ(stats.health(alone), std::min<std::uint32_t>(512u, 114u + 102u * static_cast<std::uint32_t>((t - 3'606'000) / 2'000)));
    }
}
