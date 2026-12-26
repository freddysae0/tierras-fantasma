// System 08: the creature AI (docs/sistemas/08-criaturas-y-pnj.md, R9-R13,
// R20, R25 and test cases 8-13, 19, 22).
#include "common/metrics.hpp"
#include "game/systems/s08_creatures/tests/creatures_fakes.hpp"
#include "game/core/contracts/s06_spells.hpp"
#include "game/core/contracts/s21_visibility.hpp"
#include "tests/tf_test.hpp"

#include <cmath>

using namespace tf;
using namespace tf::s08;
using namespace tf::s08::test;
using namespace std::chrono_literals;

namespace {

Player& add_player(Fixture& f, tf::test::FakeClient& client, float x, float y, std::uint8_t level = 6,
                   Faction faction = Faction::seal, const char* name = "Aldara") {
    return f.tw.spawn_player(client, {.name = name, .level = level, .faction = faction, .position = {0, x, y, Facing::south}});
}

float dist(const Entity& a, const Entity& b) { return std::hypot(a.position.x - b.position.x, a.position.y - b.position.y); }

}  // namespace

// Test case 8: wolf and player of level 6, edge distance 6.0 -> attacks; 6.1 -> no.
TF_TEST(creatures_ai_aggressive_aggro_radius_by_level) {
    Fixture f;
    f.tw.tick();
    Creature& wolf = f.spawn(1, 0, 0, 6);
    auto client = f.tw.connect();
    const float centres = 0.35f + 0.4f;  // wolf radius + player radius
    Player& player = add_player(f, client, 6.1f + centres, 0);
    f.tw.advance(300ms);
    TF_CHECK(f.state(wolf).state == AiState::idle);

    f.move(player, 5.95f + centres, 0);
    f.tw.advance(300ms);
    TF_CHECK(f.state(wolf).state == AiState::combat);
    TF_CHECK(f.combat->top_threat(wolf) == player.guid());
    TF_CHECK(client.count(Opcode::SMSG_AI_REACTION) >= 1u);
}

TF_TEST(creatures_ai_no_aggro_when_gray_or_behind_a_wall) {
    Fixture f;
    f.tw.tick();
    Creature& wolf = f.spawn(1, 0, 0, 6);
    auto client = f.tw.connect();
    Player& veteran = add_player(f, client, 3, 0, 20);  // 6 <= gray(20) = 13
    f.tw.advance(300ms);
    TF_CHECK(f.state(wolf).state == AiState::idle);

    veteran.level = 6;
    f.terrain->blocked = [](float x, float) { return x > 1.4f && x < 1.6f; };  // a wall in between
    f.tw.advance(300ms);
    TF_CHECK(f.state(wolf).state == AiState::idle);

    f.terrain->blocked = [](float, float) { return false; };
    f.tw.advance(300ms);
    TF_CHECK(f.state(wolf).state == AiState::combat);
}

// Test case 9: defensive boar and passive deer.
TF_TEST(creatures_ai_defensive_and_passive) {
    Fixture f;
    f.tw.tick();
    Creature& boar = f.spawn(2, 0, 0, 3);
    Creature& deer = f.spawn(3, 20, 0, 3);
    auto client = f.tw.connect();
    Player& player = add_player(f, client, 1.5f, 0, 3);
    f.tw.advance(500ms);
    TF_CHECK(f.state(boar).state == AiState::idle);  // does not attack on approach

    f.tw.world().events().publish(DamageDealt{player.guid(), boar.guid(), 5, DamageSchool::physical, 0, false});
    TF_CHECK(f.state(boar).state == AiState::combat);

    f.move(player, 19, 0);
    const float before = dist(player, deer);
    f.tw.world().events().publish(DamageDealt{player.guid(), deer.guid(), 5, DamageSchool::physical, 0, false});
    TF_CHECK(f.state(deer).state == AiState::flee);
    f.tw.advance(1000ms);
    TF_CHECK(dist(player, deer) > before + 2.0f);  // running away
    f.tw.advance(6000ms);
    TF_CHECK(f.state(deer).state == AiState::idle);  // never attacks
}

// S29 of odd/tasks/calidad-del-juego.md: once it stops running and nobody
// attacks it, a passive creature forgets its attacker.
TF_TEST(creatures_ai_passive_forgets_the_attacker_after_fleeing) {
    Fixture f;
    f.tw.tick();
    Creature& deer = f.spawn(3, 0, 0, 3);
    auto client = f.tw.connect();
    Player& player = add_player(f, client, 1.2f, 0, 3);
    f.combat->add_threat(deer, player, 5.0f);  // what 05 does with a hit
    f.tw.world().events().publish(DamageDealt{player.guid(), deer.guid(), 5, DamageSchool::physical, 0, false});
    f.tw.advance(5900ms);
    TF_CHECK(f.state(deer).state == AiState::flee);
    TF_CHECK(f.combat->top_threat(deer) == player.guid());
    f.tw.advance(200ms);
    TF_CHECK(f.state(deer).state == AiState::idle);
    TF_CHECK(f.combat->top_threat(deer).empty());
    TF_CHECK(!f.service().is_evading(deer));  // not immune: it can be hunted again
}

// S29: hit again on the run, it keeps running (and in combat) 6 s more.
TF_TEST(creatures_ai_passive_keeps_fleeing_while_it_is_hit) {
    Fixture f;
    f.tw.tick();
    Creature& deer = f.spawn(3, 0, 0, 3);
    auto client = f.tw.connect();
    Player& player = add_player(f, client, 1.2f, 0, 3);
    auto hit = [&] {
        f.combat->add_threat(deer, player, 5.0f);
        f.tw.world().events().publish(DamageDealt{player.guid(), deer.guid(), 5, DamageSchool::physical, 0, false});
    };
    hit();
    f.tw.advance(4000ms);
    hit();
    f.tw.advance(5900ms);
    TF_CHECK(f.state(deer).state == AiState::flee);
    TF_CHECK(f.combat->top_threat(deer) == player.guid());
    TF_CHECK(!f.combat->cleared.contains(deer.guid().raw));  // the loot rights are still there
    f.tw.advance(200ms);
    TF_CHECK(f.state(deer).state == AiState::idle);
    TF_CHECK(f.combat->top_threat(deer).empty());
    hit();  // caught up with it later: it all starts again
    TF_CHECK(f.state(deer).state == AiState::flee);
    TF_CHECK(f.combat->top_threat(deer) == player.guid());
}

// S29 with the real 05 and 03: one hit, stand still, and both are out of combat.
TF_TEST(creatures_ai_one_hit_on_an_animal_does_not_last_forever) {
    for (const std::uint32_t entry : {3u, 13u}) {  // deer and hare
        tf::test::TestWorld tw({"s03_stats", "s05_combat", "s08_creatures", "s21_movement"});
        TF_CHECK(tw.installed_ok());
        auto& combat = *tw.world().services().get<ICombat>();
        auto& stats = *tw.world().services().get<IUnitStats>();
        tw.tick();
        auto client = tw.connect();
        Player& player = tw.spawn_player(client, {.name = "Aldara", .level = 1, .position = {0, 100, 100, Facing::south}});
        tw.world().events().publish(PlayerEnteredWorld{player.guid(), false});
        tw.tick();
        Creature& animal = *tw.world().services().get<ICreatures>()->spawn(entry, Position{0, 101.2f, 100, Facing::south});
        auto hit = [&] { combat.deal_damage(player, animal, 1, DamageSchool::physical, 0, false, true); };
        hit();
        tw.advance(4000ms);
        hit();  // it was chased and hit again: the fight goes on past the first 6 s
        TF_CHECK(stats.is_alive(animal));
        tw.advance(4500ms);
        TF_CHECK(combat.in_combat(player));
        TF_CHECK(combat.in_combat(animal));
        tw.advance(2000ms);
        TF_CHECK(!combat.in_combat(player));
        TF_CHECK(!combat.in_combat(animal));
        tw.advance(11s);
        TF_CHECK_EQ(stats.health(animal), stats.max_health(animal));  // R15: healed, like after evading
        hit();  // and it can be fought again
        TF_CHECK(combat.in_combat(player));
        TF_CHECK(combat.in_combat(animal));
    }
}

// The poison of a creature that is back home and asleep puts its victim on its
// threat table again: it has to wake up and let go, however far the victim is.
TF_TEST(creatures_ai_poison_left_behind_does_not_keep_anybody_in_combat) {
    tf::test::TestWorld tw({"s03_stats", "s05_combat", "s08_creatures", "s21_movement"});
    auto& combat = *tw.world().services().get<ICombat>();
    tw.tick();
    auto client = tw.connect();
    Player& player = tw.spawn_player(client, {.name = "Aldara", .level = 10, .position = {0, 100, 100, Facing::south}});
    tw.world().events().publish(PlayerEnteredWorld{player.guid(), false});
    Creature& wolf = *tw.world().services().get<ICreatures>()->spawn(1, Position{0, 400, 400, Facing::south});
    tw.advance(5000ms);  // nobody near: it sleeps
    TF_CHECK(!combat.in_combat(player));
    combat.deal_damage(wolf, player, 1, DamageSchool::nature, 60038, false, true);
    TF_CHECK(combat.in_combat(player));
    tw.advance(60s, 100ms);
    TF_CHECK(combat.top_threat(wolf).empty());
    TF_CHECK(!combat.in_combat(player));
}

// S31: an attack that misses only adds threat (05 publishes no DamageDealt),
// and an idle creature reacts to it as if it had been hit.
TF_TEST(creatures_ai_idle_creature_reacts_to_threat_without_damage) {
    Fixture f;
    f.tw.tick();
    Creature& deer = f.spawn(3, 0, 0, 3);
    Creature& boar = f.spawn(2, 0, 5, 3);
    Creature& bandit = f.spawn(4, 0, 30, 8);
    Creature& friend_of_bandit = f.spawn(4, 2, 30, 8);
    auto client = f.tw.connect();
    Player& player = add_player(f, client, 1.2f, 0, 60);  // gray: nobody attacks on their own
    f.tw.advance(500ms);
    TF_CHECK(f.state(deer).state == AiState::idle);
    for (Creature* c : {&deer, &boar, &bandit}) f.combat->add_threat(*c, player, 0.0f);
    f.tw.tick();
    TF_CHECK(f.state(deer).state == AiState::flee);
    TF_CHECK(f.state(boar).state == AiState::combat);
    TF_CHECK(f.state(bandit).state == AiState::combat);
    TF_CHECK(f.state(friend_of_bandit).state == AiState::combat);  // R12: it calls for help too
    f.tw.advance(6100ms);
    TF_CHECK(f.state(deer).state == AiState::idle);
    TF_CHECK(f.combat->top_threat(deer).empty());
}

// S31: the threat of someone already dead does not start a fight.
TF_TEST(creatures_ai_idle_creature_forgets_the_threat_of_the_dead) {
    Fixture f;
    f.tw.tick();
    Creature& boar = f.spawn(2, 0, 0, 3);
    auto client = f.tw.connect();
    Player& player = add_player(f, client, 1.2f, 0, 3);
    f.death->ghosts.insert(player.guid().raw);
    f.combat->add_threat(boar, player, 1.0f);
    f.tw.tick();
    TF_CHECK(f.state(boar).state == AiState::idle);
    TF_CHECK(f.combat->top_threat(boar).empty());
}

// S31: threat gained on the way home is forgotten on arrival (R11).
TF_TEST(creatures_ai_evading_creature_arrives_without_threat) {
    Fixture f;
    f.tw.tick();
    Creature& boar = f.spawn(2, 0, 0, 3);
    auto client = f.tw.connect();
    Player& player = add_player(f, client, 1.2f, 0, 3);
    f.state(boar).state = AiState::evade;
    f.move(boar, 5, 0);
    f.combat->add_threat(boar, player, 1.0f);
    f.tw.advance(3000ms);
    TF_CHECK(f.state(boar).state == AiState::idle);
    TF_CHECK(f.combat->top_threat(boar).empty());
}

// A real swing of 05 that misses. The dice are random: each hit spends one
// creature (despawned), until a swing misses one that was idle.
TF_TEST(creatures_ai_a_missed_swing_does_not_last_forever) {
    for (const std::uint32_t entry : {3u, 2u}) {  // deer: runs away; boar: fights
        tf::test::TestWorld tw({"s03_stats", "s05_combat", "s08_creatures", "s21_movement"});
        auto& combat = *tw.world().services().get<ICombat>();
        auto& creatures = *tw.world().services().get<ICreatures>();
        tw.tick();
        auto client = tw.connect();
        Player& player = tw.spawn_player(client, {.name = "Aldara", .level = 1, .position = {0, 100, 100, Facing::south}});
        tw.world().events().publish(PlayerEnteredWorld{player.guid(), false});
        tw.tick();
        int damage_events = 0;
        tw.world().events().subscribe<DamageDealt>([&](const DamageDealt& e) { damage_events += e.attacker == player.guid(); });

        Creature* missed = nullptr;
        for (int attempt = 0; attempt < 300 && !missed; ++attempt) {
            Creature* c = creatures.spawn(entry, Position{0, 101.2f, 100, Facing::south});
            c->level = 60;  // hard to hit at level 1
            damage_events = 0;
            combat.start_attack(player, *c);
            for (int i = 0; i < 100 && !combat.in_combat(*c); ++i) tw.tick();  // until the swing timer is ready
            combat.stop_attack(player);
            if (damage_events == 0 && combat.in_combat(*c)) missed = c;
            else creatures.despawn(c->guid());
        }
        TF_CHECK(missed != nullptr);
        if (!missed) continue;
        tw.tick();
        TF_CHECK(missed->get<CreatureState>()->state == (entry == 3 ? AiState::flee : AiState::combat));
        tw.world().services().get<IVisibility>()->relocate(player, {0, 100, 160, Facing::south});
        tw.advance(40s);
        TF_CHECK(missed->get<CreatureState>()->state == AiState::idle);
        TF_CHECK(!combat.in_combat(player));
        TF_CHECK(!combat.in_combat(*missed));
    }
}

// The only v0.1 spell that just adds threat: the warrior's taunt (1007).
TF_TEST(creatures_ai_a_taunt_does_not_last_forever) {
    for (const std::uint32_t entry : {3u, 2u, 1u}) {  // deer, boar and a gray wolf
        tf::test::TestWorld tw({"s03_stats", "s05_combat", "s06_spells", "s08_creatures", "s21_movement"});
        TF_CHECK(tw.installed_ok());
        auto& combat = *tw.world().services().get<ICombat>();
        tw.tick();
        auto client = tw.connect();
        Player& player = tw.spawn_player(client, {.name = "Aldara", .level = 20, .position = {0, 100, 100, Facing::south}});
        tw.world().events().publish(PlayerEnteredWorld{player.guid(), false});
        tw.world().services().get<ISpells>()->learn_spell(player, 1007);
        Creature& creature = *tw.world().services().get<ICreatures>()->spawn(entry, Position{0, 101.2f, 100, Facing::south});
        creature.level = 2;
        client.send(Opcode::CMSG_CAST_SPELL, [&](ByteBuffer& b) {
            b.write_u32(1);
            b.write_u32(1007);
            b.write_u64(creature.guid().raw);
            b.write_f32(0.0f);
            b.write_f32(0.0f);
        });
        tw.tick();
        tw.tick();
        TF_CHECK_EQ(client.count(Opcode::SMSG_SPELL_FAILED), 0u);
        TF_CHECK(combat.in_combat(player));
        TF_CHECK(creature.get<CreatureState>()->state == (entry == 3 ? AiState::flee : AiState::combat));
        tw.world().services().get<IVisibility>()->relocate(player, {0, 100, 160, Facing::south});
        tw.advance(40s);
        TF_CHECK(creature.get<CreatureState>()->state == AiState::idle);
        TF_CHECK(!combat.in_combat(player));
        TF_CHECK(!combat.in_combat(creature));
    }
}

// Test case 10: three bandits of the same assist_group within 2 tiles join; one at 5 does not.
TF_TEST(creatures_ai_call_for_help) {
    Fixture f;
    f.tw.tick();
    Creature& a = f.spawn(4, 0, 0, 8);
    Creature& b = f.spawn(4, 2, 0, 8);
    Creature& c = f.spawn(4, 0, 2, 8);
    Creature& far = f.spawn(4, -5, 0, 8);
    auto client = f.tw.connect();
    Player& player = add_player(f, client, 0, 30, 8);
    f.tw.world().events().publish(DamageDealt{player.guid(), a.guid(), 5, DamageSchool::physical, 0, false});
    TF_CHECK(f.state(a).state == AiState::combat);
    TF_CHECK(f.state(b).state == AiState::combat);
    TF_CHECK(f.state(c).state == AiState::combat);
    TF_CHECK(f.state(far).state == AiState::idle);
    TF_CHECK(f.combat->top_threat(b) == player.guid());
}

TF_TEST(creatures_ai_pack_enters_combat_together) {
    Fixture f;
    f.tw.tick();
    Creature& a = f.spawn(1, 0, 0, 5);
    Creature& b = f.spawn(1, 30, 0, 5);  // far, but same pack
    f.service().join_pack(a, {false, 0, 7});
    f.service().join_pack(b, {false, 0, 7});
    auto client = f.tw.connect();
    Player& player = add_player(f, client, 0, 20, 5);
    f.tw.world().events().publish(DamageDealt{player.guid(), a.guid(), 5, DamageSchool::physical, 0, false});
    TF_CHECK(f.state(b).state == AiState::combat);
}

// Chase in a straight line and start the melee swing (05) on arrival.
TF_TEST(creatures_ai_chases_and_starts_attacking) {
    Fixture f;
    f.tw.tick();
    Creature& wolf = f.spawn(1, 0, 0, 6);
    auto client = f.tw.connect();
    Player& player = add_player(f, client, 5, 0, 6);
    f.tw.advance(300ms);
    TF_CHECK(f.state(wolf).state == AiState::combat);
    f.tw.advance(2000ms);
    TF_CHECK(f.service().settings().melee_reach >= dist(wolf, player) - wolf.radius - player.radius);
    TF_CHECK(f.combat->victim_of(wolf) == player.guid());
}

// Test case 11: flees at 14 %, comes back after 6 s, does not flee again at 10 %.
TF_TEST(creatures_ai_flee_once_at_low_health) {
    Fixture f;
    f.tw.tick();
    Creature& bandit = f.spawn(4, 0, 0, 8);
    auto client = f.tw.connect();
    Player& player = add_player(f, client, 1.2f, 0, 8);
    f.tw.world().events().publish(DamageDealt{player.guid(), bandit.guid(), 5, DamageSchool::physical, 0, false});
    f.stats->unit(bandit).health = 14;
    f.tw.tick();
    TF_CHECK(f.state(bandit).state == AiState::flee);
    f.tw.advance(3000ms);
    TF_CHECK(f.state(bandit).state == AiState::flee);
    f.tw.world().events().publish(DamageDealt{player.guid(), bandit.guid(), 1, DamageSchool::physical, 0, false});
    f.tw.advance(3100ms);
    TF_CHECK(f.state(bandit).state == AiState::combat);
    f.stats->unit(bandit).health = 10;
    f.tw.tick();
    TF_CHECK(f.state(bandit).state == AiState::combat);
}

// Test case 12: dragged past leash_radius: evades, immune, back home at full health.
TF_TEST(creatures_ai_leash_evade_and_return_home) {
    Fixture f;
    f.tw.tick();
    Creature& wolf = f.spawn(1, 0, 0, 6);
    auto client = f.tw.connect();
    Player& player = add_player(f, client, 4, 0, 6);
    f.tw.advance(300ms);
    TF_CHECK(f.state(wolf).state == AiState::combat);
    f.stats->unit(wolf).health = 40;

    // The player runs away faster than the wolf; the wolf keeps chasing.
    for (int i = 0; i < 200 && f.state(wolf).state == AiState::combat; ++i) {
        f.move(player, player.position.x + 0.4f, 0);
        f.tw.world().events().publish(DamageDealt{player.guid(), wolf.guid(), 1, DamageSchool::physical, 0, false});
        f.tw.tick();
    }
    TF_CHECK(f.state(wolf).state == AiState::evade);
    TF_CHECK(f.service().is_evading(wolf));
    TF_CHECK(f.combat->cleared.contains(wolf.guid().raw));
    TF_CHECK(f.combat->top_threat(wolf).empty());
    TF_CHECK(wolf.position.x > 25.0f);

    f.tw.advance(10s, 100ms);
    TF_CHECK(f.state(wolf).state != AiState::evade);
    TF_CHECK(std::hypot(wolf.position.x, wolf.position.y) <= 6.0f);  // home (it may wander there)
    TF_CHECK_EQ(f.stats->unit(wolf).health, f.stats->unit(wolf).max);
}

// Test case 13: no straight path to the target -> evade.
TF_TEST(creatures_ai_evades_without_a_path) {
    Fixture f;
    f.tw.tick();
    Creature& wolf = f.spawn(1, 0, 0, 6);
    auto client = f.tw.connect();
    Player& player = add_player(f, client, 8, 0, 6);
    f.terrain->blocked = [](float x, float) { return x > 3.0f && x < 4.0f; };
    f.tw.world().events().publish(DamageDealt{player.guid(), wolf.guid(), 5, DamageSchool::physical, 0, false});
    f.tw.advance(2000ms);
    TF_CHECK(f.state(wolf).state != AiState::combat);
    TF_CHECK(f.combat->cleared.contains(wolf.guid().raw));
}

TF_TEST(creatures_ai_evades_after_ten_seconds_without_progress) {
    Fixture f;
    f.tw.tick();
    Creature& wolf = f.spawn(1, 0, 0, 6);
    auto client = f.tw.connect();
    add_player(f, client, 1.0f, 0, 6);
    f.tw.advance(300ms);
    TF_CHECK(f.state(wolf).state == AiState::combat);
    f.tw.advance(9000ms);
    TF_CHECK(f.state(wolf).state == AiState::combat);
    f.tw.advance(1500ms);
    TF_CHECK(f.combat->cleared.contains(wolf.guid().raw));  // evaded (it may re-aggro right away)
}

TF_TEST(creatures_ai_target_dead_returns_home) {
    Fixture f;
    f.tw.tick();
    Creature& wolf = f.spawn(1, 0, 0, 6);
    auto client = f.tw.connect();
    Player& player = add_player(f, client, 2.0f, 0, 6);
    f.tw.advance(300ms);
    TF_CHECK(f.state(wolf).state == AiState::combat);
    f.death->ghosts.insert(player.guid().raw);
    f.tw.tick();
    TF_CHECK(f.state(wolf).state == AiState::evade);
}

// Test case 19 and R20: guards attack hostile creatures and enemy players
// that 05 lets them attack, and call other guards.
TF_TEST(creatures_ai_guards) {
    Fixture f;
    f.tw.tick();
    Creature& guard = f.spawn(101, 0, 0);
    Creature& other_guard = f.spawn(101, -7, 0);
    auto client = f.tw.connect();
    Player& enemy = add_player(f, client, 5, 0, 10, Faction::veil);
    f.combat->allow_attack = false;  // not marked for PvP
    f.tw.advance(300ms);
    TF_CHECK(f.state(guard).state == AiState::idle);

    f.combat->allow_attack = true;  // marked
    f.tw.advance(300ms);
    TF_CHECK(f.state(guard).state == AiState::combat);
    TF_CHECK(f.combat->top_threat(guard) == enemy.guid());
    TF_CHECK(f.state(other_guard).state == AiState::combat);  // help at 7 tiles (assist_radius 8)

    Fixture g;
    g.tw.tick();
    Creature& seal_guard = g.spawn(101, 0, 0);
    Creature& wolf = g.spawn(1, 6, 0, 5);
    auto friendly_client = g.tw.connect();
    add_player(g, friendly_client, 0, 2, 10, Faction::seal);  // keeps them awake, never attacked
    g.tw.advance(300ms);
    TF_CHECK(g.state(seal_guard).state == AiState::combat);
    TF_CHECK(g.combat->top_threat(seal_guard) == wolf.guid());
}

// S33: a guard does not keep fighting a creature that evades (it is immune).
TF_TEST(creatures_ai_guard_leaves_an_evading_creature) {
    Fixture f;
    f.tw.tick();
    auto client = f.tw.connect();
    add_player(f, client, 0, 5, 60);  // somebody near, or the guard sleeps
    Creature& guard = f.spawn(101, 0, 0);
    Creature& wolf = f.spawn(1, 1.5f, 0, 2);
    f.tw.advance(300ms);
    TF_CHECK(f.state(guard).state == AiState::combat);
    TF_CHECK(f.combat->victim_of(guard) == wolf.guid());
    f.state(wolf).state = AiState::evade;
    f.state(wolf).home.x = 60;
    f.tw.tick();
    f.tw.tick();
    TF_CHECK(f.state(guard).state != AiState::combat);
    TF_CHECK(f.combat->top_threat(guard).empty());
}

// Test case 22 / R25: with nobody around, idle creatures do not run their AI.
TF_TEST(creatures_ai_sleeps_without_players) {
    Fixture f;
    f.tw.tick();
    Creature& hare = f.spawn(13, 0, 0);
    const Position start = hare.position;
    f.tw.advance(20s, 100ms);
    TF_CHECK(hare.position.x == start.x && hare.position.y == start.y);
    TF_CHECK(f.state(hare).asleep);

    auto client = f.tw.connect();
    add_player(f, client, 10, 10, 1);
    f.tw.advance(20s, 100ms);
    TF_CHECK(hare.position.x != start.x || hare.position.y != start.y);  // wanders
    TF_CHECK(std::hypot(hare.position.x, hare.position.y) <= 5.1f);      // within wander_radius
}

// Land animals stroll on dry land, but a chase goes through shallow water (21
// lets players swim there) and whoever ends up in it walks out.
TF_TEST(creatures_ai_water_stops_a_stroll_but_not_a_chase) {
    Fixture f;
    f.tw.tick();
    f.terrain->water = [](float x, float) { return x > 1.0f; };
    Creature& hare = f.spawn(13, 0, 0);
    Creature& soaked = f.spawn(13, 0, 20);
    soaked.position.x = 2.0f;  // it fled into the water; its home is on land
    auto client = f.tw.connect();
    Player& player = add_player(f, client, -20, 10, 60);
    bool stayed_dry = true;
    for (int i = 0; i < 1200; ++i) {
        f.tw.tick(100ms);
        stayed_dry = stayed_dry && hare.position.x <= 1.0f;
    }
    TF_CHECK(stayed_dry);
    TF_CHECK(soaked.position.x <= 1.0f);

    Creature& wolf = f.spawn(1, 0, 0, 6);
    player.level = 6;
    f.move(player, 5.0f, 0.0f);
    f.tw.advance(3000ms);
    TF_CHECK(f.state(wolf).state == AiState::combat);
    TF_CHECK(wolf.position.x > 1.0f);
}

// Movement goes through IVisibility::relocate: 21 hears every step.
namespace {
class CountingVisibility final : public IVisibility {
public:
    explicit CountingVisibility(World& world) : world_(world) {}
    int relocations = 0;
    std::vector<Player*> players_near(const Position& at, float radius) override {
        std::vector<Player*> out;
        world_.for_each_player([&](Player& p) {
            if (std::hypot(p.position.x - at.x, p.position.y - at.y) <= radius) out.push_back(&p);
        });
        return out;
    }
    std::vector<Entity*> entities_near(const Position& at, float radius) override {
        std::vector<Entity*> out;
        for (Player* p : players_near(at, radius)) out.push_back(p);
        return out;
    }
    void send_to_nearby(const Entity&, const Packet&, bool) override {}
    float distance(const Entity& a, const Entity& b) const override {
        return std::max(0.0f, std::hypot(a.position.x - b.position.x, a.position.y - b.position.y) - a.radius - b.radius);
    }
    void relocate(Entity& entity, const Position& to) override {
        ++relocations;
        entity.position = to;
    }

private:
    World& world_;
};
}  // namespace

TF_TEST(creatures_ai_moves_through_relocate) {
    Fixture f;
    auto visibility = std::make_shared<CountingVisibility>(f.tw.world());
    f.tw.world().services().provide<IVisibility>(visibility);
    f.tw.tick();
    Creature& wolf = f.spawn(1, 0, 0, 6);
    auto client = f.tw.connect();
    add_player(f, client, 5, 0, 6);
    const Position before = wolf.position;
    f.tw.advance(1000ms);
    TF_CHECK(wolf.position.x > before.x);
    TF_CHECK(visibility->relocations > 0);
    TF_CHECK(wolf.position.facing == Facing::east);
}

// --- Walls when it runs and when it strolls (R10) ---

// A wall right behind it, open at one end: it runs along it, never through it.
TF_TEST(creatures_ai_flee_goes_round_the_walls) {
    Fixture f;
    f.tw.tick();
    f.terrain->blocked = [](float x, float y) { return x >= -4 && x < -2 && y >= -30 && y < 30; };
    Creature& deer = f.spawn(3, 0.5f, 0.5f, 5);
    auto client = f.tw.connect();
    Player& player = add_player(f, client, 2.5f, 0.5f, 5);
    f.tw.world().events().publish(DamageDealt{player.guid(), deer.guid(), 1, DamageSchool::physical, 0, false});
    float farthest = 0;
    bool inside = false;
    for (int i = 0; i < 60; ++i) {
        f.tw.tick();
        inside = inside || f.terrain->blocked(deer.position.x, deer.position.y);
        farthest = std::max(farthest, std::hypot(deer.position.x - player.position.x, deer.position.y - player.position.y));
    }
    TF_CHECK(!inside);
    TF_CHECK(farthest > 7.0f);  // in a straight line it stayed at 4, against the wall
}

// Its strolls cross to the other side by the gap, and never leave its area.
TF_TEST(creatures_ai_wander_goes_round_the_walls) {
    Fixture f;
    f.tw.tick();
    f.terrain->blocked = [](float x, float y) { return x >= 1 && x < 2 && !(y >= 2 && y < 4); };
    Creature& boar = f.spawn(2, 0.5f, 0.5f, 5);
    f.state(boar).movement = MovementType::wander;
    f.state(boar).wander_radius = 6.0f;
    auto client = f.tw.connect();
    add_player(f, client, 25.0f, 0.5f, 5);  // somebody to see it: alone, it sleeps (R25)
    bool inside = false, left = false, right = false;
    float farthest = 0;
    for (int i = 0; i < 20 * 600; ++i) {
        f.tw.tick();
        inside = inside || f.terrain->blocked(boar.position.x, boar.position.y);
        left = left || boar.position.x < 0;
        right = right || boar.position.x > 3;
        farthest = std::max(farthest, std::hypot(boar.position.x - 0.5f, boar.position.y - 0.5f));
    }
    TF_CHECK(!inside);
    TF_CHECK(left && right);
    TF_CHECK(farthest <= 8.5f);
}

// Far from everybody it does not stroll, so it looks for no way either.
TF_TEST(creatures_ai_wander_costs_nothing_far_away) {
    tf::test::TestWorld tw({"s08_creatures", "s21_movement"});
    auto terrain = std::make_shared<FakeTerrain>();
    terrain->blocked = [](float x, float y) { return std::fmod(std::abs(x), 3.0f) < 1 && std::fmod(std::abs(y), 7.0f) > 1; };
    tw.world().services().provide<ITerrain>(terrain);
    tw.tick();
    auto& service = *static_cast<CreaturesService*>(tw.world().services().get<ICreatures>());
    for (int i = 0; i < 50; ++i) service.spawn(2, {0, 500.5f + 3.0f * static_cast<float>(i), 500.5f, Facing::south});
    tw.advance(3s);
    const auto before = metrics().counter("creatures.path_searches");
    tw.advance(30s);
    TF_CHECK_EQ(service.awake_count(), 0u);
    TF_CHECK_EQ(metrics().counter("creatures.path_searches"), before);
}
