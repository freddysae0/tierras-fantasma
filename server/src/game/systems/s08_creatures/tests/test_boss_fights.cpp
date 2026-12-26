// Boss scripts running: phases, timers, each action, and the clean-up when the
// fight ends (docs/sistemas/08-criaturas-y-pnj.md, "Guiones de jefe").
#include "game/systems/s08_creatures/tests/boss_fixture.hpp"
#include "tests/tf_test.hpp"

using namespace tf;
using namespace tf::s08;
using namespace tf::s08::test;
using namespace std::chrono_literals;
using nlohmann::json;

namespace {

json one_phase(const json& on_enter) { return {{"phases", {{{"id", "uno"}, {"on_enter", on_enter}}}}}; }

struct Encounter { EncounterState state; int phase; std::uint32_t elapsed_ms; };
std::vector<Encounter> encounters(tf::test::FakeClient& client) {
    std::vector<Encounter> out;
    while (auto packet = client.expect(Opcode::SMSG_ENCOUNTER)) {
        auto& b = packet->payload;
        b.read_u64();
        TF_CHECK_EQ(b.read_u32().value(), kBoss);
        const auto state = static_cast<EncounterState>(b.read_u8().value());
        const int phase = b.read_u8().value();
        out.push_back({state, phase, b.read_u32().value()});
    }
    return out;
}

}  // namespace

TF_TEST(boss_phases_by_health_time_and_order) {
    BossFixture f("boss_phases", json::parse(R"({
        "on_start": [{"action": "say", "text": "empieza"}],
        "on_death": "muere",
        "timers": [{"at_ms": 500, "actions": [{"action": "say", "text": "siempre", "yell": false}]}],
        "phases": [
            {"id": "uno", "timers": [{"every_ms": 1000, "actions": [{"action": "say", "text": "uno"}]}]},
            {"id": "dos", "health_below_pct": 60, "duration_ms": 2000, "next": "tres", "on_enter": [{"action": "say", "text": "dos"}]},
            {"id": "tres", "timers": [{"at_ms": 500, "actions": [{"action": "set_phase", "phase": "uno"}]}]}
        ]})"));
    f.add(53, 50);
    f.pull();
    f.tw.advance(2200ms);
    TF_CHECK((f.chat->said == std::vector<std::string>{"Capitán de prueba! empieza", "Capitán de prueba: siempre", "Capitán de prueba! uno",
                                                       "Capitán de prueba! uno"}));
    auto seen = encounters(f.clients[0]);
    TF_CHECK(seen.size() == 1 && seen[0].state == EncounterState::ENCOUNTER_START && seen[0].phase == 1);

    f.chat->said.clear();
    f.boss_health(50);
    f.tw.advance(1500ms);  // the timer of the first phase is gone
    TF_CHECK((f.chat->said == std::vector<std::string>{"Capitán de prueba! dos"}));
    seen = encounters(f.clients[0]);
    TF_CHECK(seen.size() == 1 && seen[0].state == EncounterState::ENCOUNTER_PHASE && seen[0].phase == 2);

    f.chat->said.clear();
    f.tw.advance(1700ms);  // by time to the third one, that goes back to the first; the health does not ask again
    seen = encounters(f.clients[0]);
    TF_CHECK(seen.size() == 2 && seen[0].phase == 3 && seen[1].phase == 1);
    TF_CHECK(f.chat->said.empty());

    f.tw.world().events().publish(CreatureKilled{f.boss->guid(), kBoss, 20, {}, {}});
    f.tw.tick();
    seen = encounters(f.clients[0]);
    TF_CHECK(seen.size() == 1 && seen[0].state == EncounterState::ENCOUNTER_WON);
    TF_CHECK((f.chat->said == std::vector<std::string>{"Capitán de prueba! muere"}));
    TF_CHECK_EQ(f.service().fights().size(), 0u);
}

TF_TEST(boss_big_hit_goes_to_the_deepest_phase) {
    BossFixture f("boss_deep", json::parse(R"({"phases": [{"id": "a"}, {"id": "b", "health_below_pct": 70}, {"id": "c", "health_below_pct": 30}]})"));
    f.add(53, 50);
    f.pull();
    f.tw.tick();
    f.boss_health(20);
    f.tw.advance(500ms);
    const auto seen = encounters(f.clients[0]);
    TF_CHECK(seen.size() == 2 && seen[1].phase == 3);
}

// Everything a fight makes goes away when it is over.
TF_TEST(boss_reset_cleans_everything) {
    BossFixture f("boss_reset", json::parse(R"({"on_reset": ["os vais"], "phases": [{"id": "uno"}, {"id": "dos", "health_below_pct": 90, "on_enter": [
        {"action": "summon", "entry": 1, "group": "g", "at": {"from": "home", "distance": 4, "count": 3}},
        {"action": "shield_until_dead", "group": "g", "aura": 7001, "delay_ms": 100},
        {"action": "enrage", "damage_pct": 100, "haste_pct": 100, "aura": 7002},
        {"action": "zone", "shape": "circle", "radius": 5, "until_reset": true, "damage": 5}]}]})"));
    Player& player = f.add(55, 50);
    f.pull();
    f.boss_health(80);
    const auto plain = f.service().attack_info(*f.boss);
    f.tw.advance(400ms);
    TF_CHECK_EQ(f.adds(), 3u);
    TF_CHECK_EQ(f.service().damage_taken_multiplier(*f.boss), 0.0f);
    TF_CHECK(f.spells->has_aura(*f.boss, 7001) && f.spells->has_aura(*f.boss, 7002));
    const auto angry = f.service().attack_info(*f.boss);
    TF_CHECK(angry.min_damage >= 2 * plain.min_damage - 1 && angry.attack_time_ms == plain.attack_time_ms / 2);
    TF_CHECK_EQ(f.service().spell_damage_multiplier(*f.boss), 2.0f);
    TF_CHECK_EQ(f.service().fights().zone_count(), 1u);

    f.stats->unit(player).health = 0;  // the only one falls
    f.tw.advance(200ms);
    TF_CHECK(f.service().is_evading(*f.boss) || f.state(*f.boss).state == AiState::idle);
    TF_CHECK_EQ(f.adds(), 0u);
    TF_CHECK_EQ(f.service().fights().zone_count(), 0u);
    TF_CHECK_EQ(f.service().damage_taken_multiplier(*f.boss), 1.0f);
    TF_CHECK_EQ(f.service().spell_damage_multiplier(*f.boss), 1.0f);
    TF_CHECK(f.spells->auras.empty());
    TF_CHECK_EQ(f.clients[0].count(Opcode::SMSG_GROUND_ZONE_REMOVED), 1u);
    const auto seen = encounters(f.clients[0]);
    TF_CHECK(!seen.empty() && seen.back().state == EncounterState::ENCOUNTER_RESET);
    TF_CHECK(f.chat->said.back() == "Capitán de prueba! os vais");

    // And it starts again from the first phase, with every phase to come.
    f.tw.advance(2s);
    f.stats->unit(player).health = 100;
    f.pull();
    f.tw.tick();
    TF_CHECK_EQ(encounters(f.clients[0]).back().phase, 1);
    f.boss_health(80);
    f.tw.advance(300ms);
    TF_CHECK_EQ(f.adds(), 3u);
}

TF_TEST(boss_shield_falls_with_its_guardians) {
    BossFixture f("boss_shield", one_phase(json::parse(R"([
        {"action": "summon", "entry": 1, "group": "g", "at": [{"from": "boss", "dx": 3}, {"from": "boss", "dx": -3}]},
        {"action": "summon", "entry": 1, "group": "otros", "at": {"from": "boss", "dy": 4}},
        {"action": "shield_until_dead", "group": "g", "damage_taken_pct": 10, "delay_ms": 50}])")));
    f.add(55, 50);
    f.pull();
    f.tw.advance(300ms);
    std::vector<ObjectGuid> guards;
    f.tw.world().for_each_creature([&](Creature& c) {
        if (c.entry == kAdd && f.state(c).summoner == f.boss->guid() && std::abs(f.state(c).home.x - 50.5f) > 1) guards.push_back(c.guid());
    });
    TF_CHECK_EQ(guards.size(), 2u);
    if (guards.size() != 2) return;
    TF_CHECK(f.service().in_combat(*f.tw.world().find_creature(guards[0])));  // they come fighting
    TF_CHECK_EQ(f.service().damage_taken_multiplier(*f.boss), 0.1f);
    f.tw.world().events().publish(CreatureKilled{guards[0], 1, 5, {}, {}});
    f.tw.advance(100ms);
    TF_CHECK_EQ(f.service().damage_taken_multiplier(*f.boss), 0.1f);
    f.tw.world().events().publish(CreatureKilled{guards[1], 1, 5, {}, {}});
    f.tw.advance(100ms);
    TF_CHECK_EQ(f.service().damage_taken_multiplier(*f.boss), 1.0f);  // the other group does not count
}

TF_TEST(boss_summons_respect_the_limit_and_take_the_group_size) {
    BossFixture f("boss_summons", json::parse(R"({"phases": [{"id": "a", "timers": [{"at_ms": 0, "every_ms": 1000, "times": 4, "actions": [
        {"action": "summon", "entry": 1, "max_alive": 3, "level": 12, "at": {"from": "boss", "scatter": 3, "count": 2}}]}]}]})"));
    f.add(55, 50);
    f.state(*f.boss).health_mult = 2.0f;
    f.pull();
    f.tw.advance(5s);
    TF_CHECK_EQ(f.adds(), 3u);
    f.tw.world().for_each_creature([&](Creature& c) {
        if (f.state(c).summoner != f.boss->guid()) return;
        TF_CHECK_EQ(int(c.level), 12);
        TF_CHECK_EQ(f.state(c).health_mult, 2.0f);
    });
}

TF_TEST(boss_cast_waits_for_its_turn) {
    BossFixture f("boss_cast", one_phase(json::parse(R"([{"action": "cast", "spell_id": 7001, "target": "farthest"}])")));
    f.add(52, 50);
    Player& far = f.add(57, 50);
    f.spells->casting.insert(f.boss->guid().raw);
    f.pull();
    f.tw.advance(1s);
    TF_CHECK(f.spells->casts.empty());
    f.spells->casting.clear();
    f.tw.advance(100ms);
    TF_CHECK_EQ(f.spells->casts.size(), 1u);
    TF_CHECK(!f.spells->casts.empty() && f.spells->casts[0].target == far.guid() && f.spells->casts[0].spell_id == 7001);
    f.tw.advance(4s);
    TF_CHECK_EQ(f.spells->casts.size(), 1u);
}

// Whoever leaves the arena is out; when nobody is left, it goes back.
TF_TEST(boss_fight_ends_when_the_arena_is_empty) {
    json script = one_phase(json::array());
    script["arena_radius"] = 12;
    BossFixture f("boss_arena", script);
    Player& runner = f.add(55, 50);
    Player& other = f.add(52, 50);
    f.pull();
    f.combat->add_threat(*f.boss, other, 1.0f);
    f.tw.advance(300ms);
    f.move(runner, 90, 50);
    f.tw.advance(400ms);
    TF_CHECK(f.service().in_combat(*f.boss));
    TF_CHECK(f.combat->top_threat(*f.boss) == other.guid());
    f.move(other, 90, 52);
    f.tw.advance(600ms);
    TF_CHECK(!f.service().in_combat(*f.boss));
}

// Whoever loses the connection comes back in the middle of the fight.
TF_TEST(boss_fight_is_told_again_to_whoever_comes_back) {
    BossFixture f("boss_back", one_phase(json::array()));
    Player& player = f.add(53, 50);
    f.pull();
    f.tw.advance(1000ms);
    TF_CHECK_EQ(encounters(f.clients[0]).size(), 1u);
    f.tw.world().events().publish(PlayerEnteredWorld{player.guid(), false, true});
    f.tw.advance(1000ms);
    const auto seen = encounters(f.clients[0]);
    TF_CHECK(seen.size() == 1 && seen[0].state == EncounterState::ENCOUNTER_START && seen[0].elapsed_ms >= 1000);
}

TF_TEST(boss_movement_of_a_phase_keeps_it_still) {
    BossFixture f("boss_still", json::parse(R"({"phases": [{"id": "a", "movement": "stay"}, {"id": "b", "health_below_pct": 50}]})"));
    f.add(60, 50.5f);
    f.pull();
    f.tw.advance(1s);
    TF_CHECK_EQ(f.boss->position.x, 50.5f);
    f.boss_health(40);
    f.tw.advance(1s);
    TF_CHECK(f.boss->position.x > 51.0f);
}

TF_TEST(boss_despawned_ends_its_fight) {
    BossFixture f("boss_gone", one_phase(json::parse(R"([{"action": "summon", "entry": 1}])")));
    f.add(55, 50);
    f.pull();
    f.tw.advance(200ms);
    TF_CHECK_EQ(f.adds(), 1u);
    f.service().despawn(f.boss->guid());
    f.tw.advance(100ms);
    TF_CHECK_EQ(f.adds(), 0u);
    TF_CHECK_EQ(f.service().fights().size(), 0u);
}
