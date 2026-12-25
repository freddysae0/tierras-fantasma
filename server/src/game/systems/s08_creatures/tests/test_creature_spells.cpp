// Creatures that cast (R14), fight from afar (R10) and walk their round.
#include "game/systems/s08_creatures/tests/boss_fixture.hpp"
#include "tests/tf_test.hpp"

using namespace tf;
using namespace tf::s08;
using namespace tf::s08::test;
using namespace std::chrono_literals;
using nlohmann::json;

namespace {

// Fireball (7001): at an enemy, 8 tiles.
BossFixture caster(const std::string& name, const json& fields) { return BossFixture(name, nullptr, fields); }

}  // namespace

TF_TEST(creature_spells_cooldown_start_health_and_once) {
    auto f = caster("spells_times", json::parse(R"({"rank": 1, "spells": [
        {"spell_id": 7002, "cooldown_ms": 0, "below_health_pct": 50},
        {"spell_id": 7001, "cooldown_ms": 4000, "initial_ms": 2000}]})"));
    f.add(51.5f, 50.5f);
    f.pull();
    f.tw.advance(1900ms);
    TF_CHECK(f.spells->casts.empty());
    f.tw.advance(400ms);
    TF_CHECK(f.spells->casts.size() == 1 && f.spells->casts[0].spell_id == 7001 && f.spells->casts[0].target == f.players[0]->guid());
    f.tw.advance(3500ms);
    TF_CHECK_EQ(f.spells->casts.size(), 1u);
    f.tw.advance(800ms);
    TF_CHECK_EQ(f.spells->casts.size(), 2u);
    f.boss_health(40);
    f.combat->hits.clear();
    for (int i = 0; i < 16; ++i) {  // it keeps being hit: no evade
        f.tw.advance(1s);
        f.tw.world().events().publish(DamageDealt{f.players[0]->guid(), f.boss->guid(), 1, DamageSchool::physical, 0, false});
    }
    const auto once = std::count_if(f.spells->casts.begin(), f.spells->casts.end(), [](const auto& c) { return c.spell_id == 7002; });
    TF_CHECK_EQ(once, 1);
}

// It fights from its distance, comes round the corner to see its prey, and
// stands still while it casts.
TF_TEST(creature_caster_keeps_its_range_and_needs_to_see) {
    auto f = caster("spells_range", json::parse(R"({"rank": 1, "preferred_range": 7, "spells": [{"spell_id": 7001, "cooldown_ms": 1000}]})"));
    f.terrain->blocked = [](float x, float y) { return x >= 54 && x < 55 && y > 48 && y < 53; };
    Player& player = f.add(56.5f, 50.5f);
    f.pull();
    f.tw.advance(400ms);
    TF_CHECK(f.spells->casts.empty());  // the wall is between them
    f.tw.advance(5s);
    TF_CHECK(!f.spells->casts.empty());
    TF_CHECK(std::hypot(f.boss->position.x - player.position.x, f.boss->position.y - player.position.y) > 2.0f);
    TF_CHECK(f.combat->victim_of(*f.boss).empty());

    f.spells->casting.insert(f.boss->guid().raw);
    const Position before = f.boss->position;
    f.move(player, 56.5f, 62);  // it goes away
    f.tw.advance(1s);
    TF_CHECK(f.boss->position.x == before.x && f.boss->position.y == before.y);
    f.spells->casting.clear();
    f.tw.advance(1s);
    TF_CHECK(f.boss->position.y != before.y);
}

TF_TEST(creature_caster_steps_back_only_if_its_template_says_so) {
    for (const bool keeps : {false, true}) {
        auto f = caster("spells_back", {{"rank", 1}, {"preferred_range", 7}, {"keep_distance", keeps},
                                        {"spells", json::parse(R"([{"spell_id": 7001, "cooldown_ms": 60000}])")}});
        f.add(51.7f, 50.5f);
        f.pull();
        f.tw.advance(3s);
        if (keeps) {
            TF_CHECK(f.boss->position.x < 48.5f);
        } else {
            TF_CHECK_EQ(f.boss->position.x, 50.5f);
            TF_CHECK(f.combat->victim_of(*f.boss) == f.players[0]->guid());  // and swings meanwhile
        }
    }
}

TF_TEST(creature_stationary_never_leaves_its_place) {
    auto f = caster("stationary", json::parse(R"({"rank": 1, "stationary": true})"));
    f.add(56, 50);
    f.pull();
    f.tw.advance(3s);
    TF_CHECK(f.boss->position.x == 50.5f && f.boss->position.y == 50.5f);
}

// Everything real but the content: the bar is seen, and it hurts.
TF_TEST(creature_spell_with_the_real_systems) {
    const auto config = boss_config("spells_real", nullptr, json::parse(R"({"rank": 0, "preferred_range": 6, "spells": [{"spell_id": 7001, "cooldown_ms": 8000}]})"));
    tf::test::TestWorld tw({"s03_stats", "s05_combat", "s06_spells", "s08_creatures", "s21_movement"}, config);
    TF_CHECK(tw.installed_ok());
    tw.tick();
    auto client = tw.connect();
    Player& player = tw.spawn_player(client, {.name = "Aldara", .level = 20, .position = {0, 105, 100, Facing::south}});
    tw.world().events().publish(PlayerEnteredWorld{player.guid(), false});
    std::vector<DamageDealt> hits;
    tw.world().events().subscribe<DamageDealt>([&](const DamageDealt& e) { hits.push_back(e); });
    auto* creatures = tw.world().services().get<ICreatures>();
    auto run = [&](float mult) {
        hits.clear();
        Creature* mage = creatures->spawn_at({.entry = kBoss, .position = {0, 100, 100, Facing::south}, .level = 20, .damage_mult = mult});
        for (int i = 0; i < 200 && hits.empty(); ++i) tw.tick();
        TF_CHECK(!hits.empty() && hits[0].attacker == mage->guid() && hits[0].spell_id == 7001);
        const auto amount = hits.empty() ? 0u : hits[0].amount;
        creatures->despawn(mage->guid());
        return amount;
    };
    const auto normal = run(1.0f);
    TF_CHECK(client.count(Opcode::SMSG_SPELL_START) >= 1u);
    TF_CHECK(client.count(Opcode::SMSG_SPELL_GO) >= 1u);
    TF_CHECK(run(0.1f) * 3 < normal);  // the group size counts for spells too

    // The shield of a boss counts in 05, and a push does not break a cast (06).
    auto& combat = *tw.world().services().get<ICombat>();
    auto& spells = *tw.world().services().get<ISpells>();
    Creature* mage = creatures->spawn_at({.entry = kBoss, .position = {0, 100, 100, Facing::south}, .level = 20});
    TF_CHECK(combat.deal_damage(player, *mage, 100, DamageSchool::holy, 0) > 0);
    mage->get<CreatureState>()->damage_taken = 0.0f;
    TF_CHECK_EQ(combat.deal_damage(player, *mage, 100, DamageSchool::holy, 0), 0u);
    for (int i = 0; i < 100 && !spells.is_casting(*mage); ++i) tw.tick();
    TF_CHECK(spells.is_casting(*mage));
    const Position from{0, mage->position.x - 1, mage->position.y, Facing::south};
    tw.world().events().publish(EntityMoved{mage->guid(), from, mage->position, true});
    TF_CHECK(spells.is_casting(*mage));
    tw.world().events().publish(EntityMoved{mage->guid(), from, mage->position});
    TF_CHECK(!spells.is_casting(*mage));
}

// ---------------------------------------------------------------- patrol ---

namespace {

SpawnRequest patrol(bool loop) {
    SpawnRequest r{.entry = 2, .position = {1000, 10, 10, Facing::south}, .level = 5};
    r.patrol.loop = loop;
    r.patrol.stops = {{10, 10, 0}, {16, 10, 1000}, {16, 16, 0}};
    return r;
}

// The order in which it goes by the stops.
std::string round_of(Fixture& f, const Creature& c, const PatrolRoute& route, int seconds) {
    std::string out;
    for (int i = 0; i < seconds * 20; ++i) {
        f.tw.tick();
        for (std::size_t s = 0; s < route.stops.size(); ++s) {
            if (std::hypot(c.position.x - route.stops[s].x, c.position.y - route.stops[s].y) > 0.2f) continue;
            const char name = static_cast<char>('A' + s);
            if (out.empty() || out.back() != name) out.push_back(name);
        }
    }
    return out;
}

}  // namespace

TF_TEST(creature_patrol_goes_round_or_back_and_forth) {
    for (const bool loop : {true, false}) {
        Fixture f;
        f.tw.tick();
        auto client = f.tw.connect();
        f.tw.spawn_player(client, {.name = "Aldara", .level = 60, .position = {1000, 30, 10, Facing::south}});
        const auto request = patrol(loop);
        Creature* boar = f.service().spawn_at(request);
        TF_CHECK(boar != nullptr);
        if (!boar) return;
        const auto round = round_of(f, *boar, request.patrol, 40);
        TF_CHECK_EQ(round.substr(0, 6), std::string(loop ? "ABCABC" : "ABCBAB"));
    }
}

TF_TEST(creature_patrol_goes_on_after_a_fight) {
    Fixture f;
    f.tw.tick();
    auto client = f.tw.connect();
    Player& player = f.tw.spawn_player(client, {.name = "Aldara", .level = 60, .position = {1000, 13, 18, Facing::south}});
    const auto request = patrol(true);
    Creature* boar = f.service().spawn_at(request);
    if (!boar) return;
    f.tw.advance(2s);
    TF_CHECK(boar->position.x > 11);
    f.combat->add_threat(*boar, player, 1);
    f.tw.advance(2s);
    TF_CHECK(boar->position.y > 11);
    f.move(player, 13, 35);
    f.combat->clear_threat(*boar);
    f.stats->unit(player).health = 0;
    const auto round = round_of(f, *boar, request.patrol, 20);
    TF_CHECK_EQ(round.substr(0, 2), std::string("BC"));
}

TF_TEST(creature_patrol_of_a_fixed_spawn_uses_marks_of_its_place) {
    const auto config = boss_config("patrol_marks", nullptr, json::object());
    const auto path = std::filesystem::path(config.substr(16, config.size() - 17)) / "s08_creatures" / "creature_spawns.json";
    std::ofstream(path) << R"({"fixed": [{"entry": 2, "anchor": {"map": 0, "x": 10, "y": 10}, "patrol": {"mode": "PING_PONG",
        "points": [{"dx": 0, "dy": 0}, {"mark": "puerta", "place": "city_human", "dy": 1, "wait_ms": 500}, {"mark": "nada"}]}}], "rules": []})";
    Fixture f(config);
    f.terrain->marks["city_human/puerta"] = {0, 14, 10, Facing::south};
    f.tw.tick();
    TF_CHECK_EQ(f.service().spawn_points().size(), 1u);
    if (f.service().spawn_points().empty()) return;
    const auto& route = f.service().spawn_points()[0].patrol;
    TF_CHECK(route != nullptr);
    if (!route) return;
    TF_CHECK(!route->loop && route->stops.size() == 2);  // the mark that is not there is left out
    TF_CHECK(route->stops[1].x == 14 && route->stops[1].y == 11 && route->stops[1].wait_ms == 500);
}
