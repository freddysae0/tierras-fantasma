// S42 of odd/tasks/calidad-del-juego.md: nobody can attack the spirit healer
// (07, R9), so she is always at her graveyard; and a passive creature that does
// not wander goes back to its place after running away. Neither can the neutral
// NPCs with a service (sellers, teachers, those with quests) be attacked.
#include "game/core/contracts/s06_spells.hpp"
#include "game/core/contracts/s21_visibility.hpp"
#include "game/core/game_events.hpp"
#include "game/systems/s08_creatures/tests/creatures_fakes.hpp"
#include "tests/tf_test.hpp"

#include <cmath>

using namespace tf;
using namespace tf::s08;
using namespace tf::s08::test;
using namespace std::chrono_literals;

namespace {

constexpr std::uint32_t kDeer = 3;
constexpr std::uint32_t kSpiritHealer = 120, kNeutralSeller = 2298;
constexpr std::uint32_t kTaunt = 1007, kFireball = 7001, kCurse = 8002, kRoots = 9003;
constexpr std::uint32_t kAreaDamage = 7004, kAreaRoot = 7005;  // around the caster

float from_home(Fixture& f, Creature& c) {
    return std::hypot(c.position.x - f.state(c).home.x, c.position.y - f.state(c).home.y);
}

// A deer that stays where it was placed instead of strolling.
Creature& standing_deer(Fixture& f) {
    Creature& deer = f.spawn(kDeer, 0, 0, 3);
    f.state(deer).movement = MovementType::idle;
    return deer;
}

void hit(Fixture& f, Player& player, Creature& creature) {
    f.combat->add_threat(creature, player, 5.0f);
    f.tw.world().events().publish(DamageDealt{player.guid(), creature.guid(), 5, DamageSchool::physical, 0, false});
}

}  // namespace

namespace {

void check_cannot_be_attacked(std::uint32_t entry, NpcFlag service) {
    for (const Faction faction : {Faction::seal, Faction::veil}) {
        tf::test::TestWorld tw({"s03_stats", "s05_combat", "s06_spells", "s08_creatures", "s21_movement"});
        TF_CHECK(tw.installed_ok());
        auto& combat = *tw.world().services().get<ICombat>();
        auto& spells = *tw.world().services().get<ISpells>();
        auto& stats = *tw.world().services().get<IUnitStats>();
        auto& creatures = *tw.world().services().get<ICreatures>();
        tw.tick();
        auto client = tw.connect();
        Player& player = tw.spawn_player(
            client, {.name = "Aldara", .class_id = 7, .level = 20, .faction = faction, .position = {0, 100, 100, Facing::east}});
        tw.world().events().publish(PlayerEnteredWorld{player.guid(), false});
        Creature& npc = *creatures.spawn(entry, {0, 101.2f, 100, Facing::south});
        Creature& boar = *creatures.spawn(2, {0, 98.8f, 100, Facing::south});  // the area spells do work
        tw.tick();

        TF_CHECK(!combat.can_attack(player, npc));
        client.take_received();
        client.send(Opcode::CMSG_ATTACK_START, [&](ByteBuffer& b) {
            b.write_u64(npc.guid().raw);
            b.write_u8(0);
        });
        tw.tick();
        auto error = client.expect(Opcode::SMSG_ATTACK_SWING_ERROR);
        TF_CHECK(error.has_value());
        if (error) {
            ByteBuffer b(std::span(error->payload.data()));
            TF_CHECK(static_cast<AttackSwingError>(b.read_u8().value_or(0xFF)) == AttackSwingError::SWING_CANT_ATTACK);
        }
        TF_CHECK(combat.victim_of(player).empty());

        for (const auto spell : {kTaunt, kFireball, kCurse, kRoots, kAreaDamage, kAreaRoot}) {
            spells.learn_spell(player, spell);
            stats.modify_power(player, 100000);
            client.take_received();
            client.send(Opcode::CMSG_CAST_SPELL, [&](ByteBuffer& b) {
                b.write_u32(1);
                b.write_u32(spell);
                b.write_u64(npc.guid().raw);
                b.write_f32(0.0f);
                b.write_f32(0.0f);
            });
            tw.tick();
            const bool area = spell == kAreaDamage || spell == kAreaRoot;
            auto failed = client.expect(Opcode::SMSG_SPELL_FAILED);
            TF_CHECK_EQ(failed.has_value(), !area);
            if (failed) {
                ByteBuffer b(std::span(failed->payload.data()));
                b.read_u64();
                b.read_u32();
                b.read_u32();
                TF_CHECK(static_cast<SpellFailReason>(b.read_u8().value_or(0xFF)) == SpellFailReason::SPELL_FAILED_BAD_TARGET);
            }
            TF_CHECK(!spells.has_aura(npc, spell));
            tw.advance(1600ms);  // global cooldown
        }
        TF_CHECK(combat.in_combat(boar));
        tw.advance(10s);
        TF_CHECK(npc.get<CreatureState>()->state == AiState::idle);
        TF_CHECK(!combat.in_combat(npc));
        TF_CHECK_EQ(stats.health(npc), stats.max_health(npc));
        TF_CHECK(npc.position.x == 101.2f && npc.position.y == 100.0f);
        TF_CHECK(creatures.can_interact(player, npc, service));
    }
}

}  // namespace

TF_TEST(creatures_spirit_healer_cannot_be_attacked) { check_cannot_be_attacked(kSpiritHealer, NpcFlag::spirit_healer); }

TF_TEST(creatures_neutral_npc_with_a_service_cannot_be_attacked) {
    check_cannot_be_attacked(kNeutralSeller, NpcFlag::vendor);
    // The rest goes on as it was: the deer, and the sellers of the other side.
    tf::test::TestWorld tw({"s03_stats", "s05_combat", "s08_creatures"});
    auto client = tw.connect();
    Player& player = tw.spawn_player(client, {.name = "Aldara", .level = 20, .faction = Faction::veil, .position = {0, 100, 100, Facing::east}});
    auto& creatures = *tw.world().services().get<ICreatures>();
    const auto& combat = *tw.world().services().get<ICombat>();
    TF_CHECK(!combat.can_attack(player, *creatures.spawn(3520, player.position)));  // a neutral civilian without a trade: the ghost child of the 5th dungeon
    TF_CHECK(combat.can_attack(player, *creatures.spawn(kDeer, player.position)));
    TF_CHECK(combat.can_attack(player, *creatures.spawn(103, player.position)));  // Tomás el Mesonero, of the Sello
}

// With nobody around it does not fall asleep (R25) halfway.
TF_TEST(creatures_passive_that_does_not_wander_returns_after_fleeing) {
    Fixture f;
    f.tw.tick();
    Creature& deer = standing_deer(f);
    auto client = f.tw.connect();
    Player& player = f.tw.spawn_player(client, {.name = "Aldara", .level = 3, .position = {0, 1.2f, 0, Facing::south}});
    hit(f, player, deer);
    f.tw.advance(3000ms);
    TF_CHECK(from_home(f, deer) > 8.0f);
    f.move(player, 500, 500);
    f.tw.advance(3200ms);
    TF_CHECK(f.state(deer).state == AiState::idle);
    const float far = from_home(f, deer);
    TF_CHECK(far > 8.0f);
    f.tw.advance(1000ms);
    TF_CHECK(from_home(f, deer) < far);
    TF_CHECK(!f.service().is_evading(deer));
    f.tw.advance(30s);
    TF_CHECK(from_home(f, deer) < 0.1f);
    TF_CHECK(f.state(deer).state == AiState::idle);
}

TF_TEST(creatures_passive_can_be_hunted_on_its_way_back) {
    Fixture f;
    f.tw.tick();
    Creature& deer = standing_deer(f);
    auto client = f.tw.connect();
    Player& player = f.tw.spawn_player(client, {.name = "Aldara", .level = 3, .position = {0, 1.2f, 0, Facing::south}});
    hit(f, player, deer);
    f.tw.advance(7000ms);
    TF_CHECK(f.state(deer).state == AiState::idle);
    hit(f, player, deer);
    TF_CHECK(f.state(deer).state == AiState::flee);
    f.tw.advance(60s);
    TF_CHECK(from_home(f, deer) < 0.1f);
}

TF_TEST(creatures_passive_returns_even_if_the_way_is_blocked) {
    Fixture f;
    f.tw.tick();
    Creature& deer = standing_deer(f);
    auto client = f.tw.connect();
    Player& player = f.tw.spawn_player(client, {.name = "Aldara", .level = 3, .position = {0, 1.2f, 0, Facing::south}});
    hit(f, player, deer);
    f.tw.advance(5000ms);
    f.terrain->blocked = [](float x, float) { return x < -4.0f && x > -5.0f; };
    f.tw.advance(30s);
    TF_CHECK(from_home(f, deer) < 0.1f);
}
