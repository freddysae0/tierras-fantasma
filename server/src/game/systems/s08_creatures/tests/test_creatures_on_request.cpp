// System 08: creatures placed by other systems (ICreatures::spawn_at,
// despawn_map, in_combat) and walking round obstacles (R10, test case 14).
#include "game/systems/s08_creatures/tests/creatures_fakes.hpp"
#include "tests/tf_test.hpp"

#include <cmath>

using namespace tf;
using namespace tf::s08;
using namespace tf::s08::test;
using namespace std::chrono_literals;

namespace {

Player& add_player(Fixture& f, tf::test::FakeClient& client, float x, float y, std::uint32_t map = 0) {
    return f.tw.spawn_player(client, {.name = "Aldara", .level = 6, .faction = Faction::seal,
                                      .position = {map, x, y, Facing::south}});
}

void hit(Fixture& f, const Player& player, const Creature& creature) {
    f.tw.world().events().publish(DamageDealt{player.guid(), creature.guid(), 5, DamageSchool::physical, 0, false});
}

}  // namespace

TF_TEST(creatures_spawn_at_uses_the_level_and_the_multipliers) {
    Fixture f;
    f.tw.tick();
    ICreatures& creatures = f.service();
    Creature* plain = creatures.spawn_at({.entry = 1, .position = {1000, 5, 5, Facing::south}, .level = 10});
    Creature* strong = creatures.spawn_at(
        {.entry = 1, .position = {1000, 9, 5, Facing::south}, .level = 10, .health_mult = 2.5f, .damage_mult = 2.0f});
    TF_CHECK(plain && strong);
    if (!plain || !strong) return;
    TF_CHECK_EQ(int(strong->level), 10);
    TF_CHECK_EQ(strong->position.map_id, 1000u);
    TF_CHECK_EQ(f.stats->unit(*strong).health_mod, 2.5f * f.stats->unit(*plain).health_mod);
    TF_CHECK_EQ(creatures.attack_info(*strong).min_damage, 2 * creatures.attack_info(*plain).min_damage);

    Creature* rolled = creatures.spawn_at({.entry = 1, .position = {1000, 5, 9, Facing::south}});
    TF_CHECK(rolled && rolled->level >= 2 && rolled->level <= 8);  // 0 = from the template

    TF_CHECK(creatures.spawn_at({.entry = 4242, .position = {1000, 5, 5, Facing::south}}) == nullptr);
    f.terrain->blocked = [](float x, float) { return x > 20; };
    TF_CHECK(creatures.spawn_at({.entry = 1, .position = {1000, 25, 5, Facing::south}}) == nullptr);
}

TF_TEST(creatures_spawn_at_packs_fight_together_and_never_mix) {
    Fixture f;
    f.tw.tick();
    ICreatures& creatures = f.service();
    auto place = [&](std::uint32_t map, float x, std::uint32_t pack) {
        return creatures.spawn_at({.entry = 1, .position = {map, x, 0, Facing::south}, .level = 5, .pack_id = pack});
    };
    Creature* a = place(1000, 0, 7);
    Creature* b = place(1000, 30, 7);
    Creature* other_pack = place(1000, 32, 8);
    Creature* other_copy = place(1001, 0, 7);
    TF_CHECK(a && b && other_pack && other_copy);
    if (!a || !b || !other_pack || !other_copy) return;
    auto client = f.tw.connect();
    Player& player = add_player(f, client, 0, 20, 1000);
    TF_CHECK(!creatures.in_combat(*a));
    hit(f, player, *a);
    TF_CHECK(creatures.in_combat(*a));
    TF_CHECK(creatures.in_combat(*b));
    TF_CHECK(!creatures.in_combat(*other_pack));
    TF_CHECK(!creatures.in_combat(*other_copy));
}

TF_TEST(creatures_in_combat_is_false_evading_and_dead) {
    Fixture f;
    f.tw.tick();
    Creature& wolf = f.spawn(1, 0, 0, 6);
    auto client = f.tw.connect();
    Player& player = add_player(f, client, 3, 0);
    hit(f, player, wolf);
    TF_CHECK(f.service().in_combat(wolf));
    f.state(wolf).state = AiState::evade;
    TF_CHECK(!f.service().in_combat(wolf));
    f.state(wolf).state = AiState::dead;
    TF_CHECK(!f.service().in_combat(wolf));
}

TF_TEST(creatures_despawn_map_empties_only_that_map) {
    Fixture f;
    f.tw.tick();
    ICreatures& creatures = f.service();
    const Creature* a = creatures.spawn_at({.entry = 1, .position = {1000, 0, 0, Facing::south}});
    const Creature* corpse = creatures.spawn_at({.entry = 1, .position = {1000, 5, 0, Facing::south}});
    const Creature* elsewhere = creatures.spawn_at({.entry = 1, .position = {1001, 0, 0, Facing::south}});
    TF_CHECK(a && corpse && elsewhere);
    if (!a || !corpse || !elsewhere) return;
    const auto a_guid = a->guid(), corpse_guid = corpse->guid(), elsewhere_guid = elsewhere->guid();
    f.tw.world().events().publish(CreatureKilled{corpse_guid, 1, 5, {}, {}});
    std::size_t despawned = 0;
    f.tw.world().events().subscribe<EntityDespawned>([&](const EntityDespawned&) { ++despawned; });
    creatures.despawn_map(1000);
    TF_CHECK(f.tw.world().find_creature(a_guid) == nullptr);
    TF_CHECK(f.tw.world().find_creature(corpse_guid) == nullptr);
    TF_CHECK(f.tw.world().find_creature(elsewhere_guid) != nullptr);
    TF_CHECK_EQ(despawned, 2u);
    f.tw.advance(400s, 1000ms);  // nothing of that map comes back
    f.tw.world().for_each_creature([&](Creature& c) { TF_CHECK(c.position.map_id != 1000u); });
}

// Test case 14: a wall between the wolf and its prey, with a way round it.
TF_TEST(creatures_path_goes_round_a_wall) {
    Fixture f;
    f.tw.tick();
    Creature& wolf = f.spawn(1, 0.5f, 0.5f, 6);
    auto client = f.tw.connect();
    Player& player = add_player(f, client, 8.5f, 0.5f);
    f.terrain->blocked = [](float x, float y) { return x >= 4 && x < 6 && y > -6 && y < 6; };
    hit(f, player, wolf);
    bool inside_wall = false;
    for (int i = 0; i < 160 && f.combat->victim_of(wolf).empty(); ++i) {
        f.tw.tick();
        inside_wall = inside_wall || f.terrain->blocked(wolf.position.x, wolf.position.y);
    }
    TF_CHECK(!inside_wall);
    TF_CHECK(f.combat->victim_of(wolf) == player.guid());  // it got there and bites
    TF_CHECK(f.state(wolf).state == AiState::combat);
}

// And back home, also round the wall.
TF_TEST(creatures_path_home_goes_round_a_wall) {
    Fixture f;
    f.tw.tick();
    Creature& wolf = f.spawn(1, 0.5f, 0.5f, 6);
    f.terrain->blocked = [](float x, float y) { return x >= 4 && x < 6 && y > -6 && y < 6; };
    f.move(wolf, 9.5f, 0.5f);
    f.state(wolf).state = AiState::evade;
    float longest_step = 0;
    for (int i = 0; i < 160 && f.state(wolf).state == AiState::evade; ++i) {
        const Position before = wolf.position;
        f.tw.tick();
        longest_step = std::max(longest_step, std::hypot(wolf.position.x - before.x, wolf.position.y - before.y));
    }
    TF_CHECK(f.state(wolf).state == AiState::idle);
    TF_CHECK(longest_step < 0.5f);  // it walked: nobody put it there
}
