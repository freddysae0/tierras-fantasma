// R11 of docs/sistemas/08 (S33 of odd/tasks/calidad-del-juego.md): an evading
// creature is immune. With the real 03, 05, 06, 08 and 21.
#include "game/core/contracts/s03_stats.hpp"
#include "game/core/contracts/s05_combat.hpp"
#include "game/core/contracts/s06_spells.hpp"
#include "game/core/contracts/s21_visibility.hpp"
#include "game/core/game_events.hpp"
#include "game/systems/s08_creatures/creatures.hpp"
#include "tests/support/test_world.hpp"
#include "tests/tf_test.hpp"

#include <optional>

using namespace tf;
using namespace tf::s08;
using namespace std::chrono_literals;

namespace {

constexpr std::uint32_t kBoar = 2;
constexpr std::uint32_t kTaunt = 1007;
constexpr std::uint32_t kFireball = 7001;     // 2.5 s cast
constexpr std::uint32_t kAreaDamage = 7004;   // around the caster
constexpr std::uint32_t kAreaRoot = 7005;     // around the caster
constexpr std::uint32_t kCurse = 8002;        // periodic damage, 15 s

// A level 20 mage next to a level 1 boar.
struct Scene {
    tf::test::TestWorld tw{{"s03_stats", "s05_combat", "s06_spells", "s08_creatures", "s21_movement"}};
    ICombat& combat = *tw.world().services().get<ICombat>();
    ISpells& spells = *tw.world().services().get<ISpells>();
    IUnitStats& stats = *tw.world().services().get<IUnitStats>();
    tf::test::FakeClient client = tw.connect();
    Player* player = nullptr;
    Creature* boar = nullptr;
    int damage = 0;  // DamageDealt events on the boar

    Scene() {
        tw.tick();
        player = &tw.spawn_player(client, {.name = "Aldara", .class_id = 7, .level = 20, .position = {0, 100, 100, Facing::east}});
        tw.world().events().publish(PlayerEnteredWorld{player->guid(), false});
        for (const auto spell : {kTaunt, kFireball, kAreaDamage, kAreaRoot, kCurse}) spells.learn_spell(*player, spell);
        boar = tw.world().services().get<ICreatures>()->spawn(kBoar, {0, 101.2f, 100, Facing::south});
        tw.world().events().subscribe<DamageDealt>([this](const DamageDealt& e) { damage += e.victim == boar->guid(); });
        tw.tick();
    }

    CreatureState& state() { return *boar->get<CreatureState>(); }

    void fight() {
        combat.deal_damage(*player, *boar, 1, DamageSchool::physical, 0, false, true);
        tw.tick();
        TF_CHECK(state().state == AiState::combat);
    }
    // As if it had been dragged too far; `home` tiles away it has a while to run.
    void evade(float home = 200.0f) {
        state().combat_start.x += 100.0f;
        state().home.x += home;
        tw.tick();
        TF_CHECK(state().state == AiState::evade);
    }
    void stand_next_to_it() {
        Position at = boar->position;
        at.x -= 1.2f;
        tw.world().services().get<IVisibility>()->relocate(*player, at);
    }
    // The answer to CMSG_CAST_SPELL: a reason, or nothing if it was cast.
    std::optional<SpellFailReason> cast(std::uint32_t spell_id) {
        stats.modify_power(*player, 100000);
        client.take_received();
        client.send(Opcode::CMSG_CAST_SPELL, [&](ByteBuffer& b) {
            b.write_u32(1);
            b.write_u32(spell_id);
            b.write_u64(boar->guid().raw);
            b.write_f32(0.0f);
            b.write_f32(0.0f);
        });
        tw.tick();
        return failure();
    }
    std::optional<SpellFailReason> failure() {
        auto packet = client.expect(Opcode::SMSG_SPELL_FAILED);
        if (!packet) return std::nullopt;
        ByteBuffer b(std::span(packet->payload.data()));
        b.read_u64();
        b.read_u32();
        b.read_u32();
        return static_cast<SpellFailReason>(b.read_u8().value_or(0xFF));
    }
    // The boar is evading, unhurt and hated by nobody, and nobody is fighting.
    void check_untouched() {
        TF_CHECK(state().state == AiState::evade);
        TF_CHECK_EQ(damage, 0);
        TF_CHECK(combat.top_threat(*boar).empty());
        TF_CHECK(combat.tapped_by(*boar).empty());
        TF_CHECK(!combat.in_combat(*player));
    }
    void forget_the_fight() {
        tw.advance(6000ms);  // 5 s without hostile actions
        TF_CHECK(!combat.in_combat(*player));
        damage = 0;
        stand_next_to_it();
    }
};

}  // namespace

TF_TEST(creatures_evading_cannot_be_hit) {
    Scene s;
    s.fight();
    s.evade();
    s.forget_the_fight();
    const auto health = s.stats.health(*s.boar);

    s.client.take_received();
    s.client.send(Opcode::CMSG_ATTACK_START, [&](ByteBuffer& b) {
        b.write_u64(s.boar->guid().raw);
        b.write_u8(0);
    });
    s.tw.tick();
    auto error = s.client.expect(Opcode::SMSG_ATTACK_SWING_ERROR);
    TF_CHECK(error.has_value());
    if (error) {
        ByteBuffer b(std::span(error->payload.data()));
        TF_CHECK(static_cast<AttackSwingError>(b.read_u8().value_or(0xFF)) == AttackSwingError::SWING_CANT_ATTACK);
    }
    TF_CHECK(s.combat.victim_of(*s.player).empty());
    // Damage that does not ask first (auras, objects) does nothing either.
    TF_CHECK_EQ(s.combat.deal_damage(*s.player, *s.boar, 50, DamageSchool::fire, kFireball), 0u);
    TF_CHECK_EQ(s.stats.health(*s.boar), health);
    s.check_untouched();
}

// The swings of a fight in progress stop too, and the player is told why.
TF_TEST(creatures_evading_stops_the_auto_attack) {
    Scene s;
    TF_CHECK(s.combat.start_attack(*s.player, *s.boar));
    s.fight();
    s.client.take_received();
    s.evade();
    s.tw.tick();
    TF_CHECK(s.combat.victim_of(*s.player).empty());
    TF_CHECK_EQ(s.client.count(Opcode::SMSG_ATTACK_SWING_ERROR), 1u);
}

TF_TEST(creatures_evading_are_immune_to_spells) {
    Scene s;
    s.fight();
    s.evade();
    s.forget_the_fight();
    const auto health = s.stats.health(*s.boar);

    for (const auto spell : {kTaunt, kFireball, kCurse}) {
        s.stand_next_to_it();
        const auto reason = s.cast(spell);
        TF_CHECK(reason == SpellFailReason::SPELL_FAILED_IMMUNE);
    }
    // Area spells are cast (they have no target), but leave it out.
    for (const auto spell : {kAreaDamage, kAreaRoot}) {
        s.stand_next_to_it();
        TF_CHECK(!s.cast(spell).has_value());
        s.tw.advance(1600ms);  // global cooldown
    }
    TF_CHECK(!s.spells.apply_aura(*s.boar, kCurse, s.player->guid()));
    for (const auto spell : {kAreaRoot, kCurse}) TF_CHECK(!s.spells.has_aura(*s.boar, spell));
    TF_CHECK_EQ(s.stats.health(*s.boar), health);
    s.check_untouched();
}

// It started to evade while the spell was being cast.
TF_TEST(creatures_evading_are_immune_to_a_cast_in_progress) {
    Scene s;
    s.fight();
    TF_CHECK(!s.cast(kFireball).has_value());
    s.tw.advance(2300ms);
    TF_CHECK(s.spells.is_casting(*s.player));
    s.damage = 0;
    s.evade();
    s.tw.advance(300ms);
    TF_CHECK(!s.spells.is_casting(*s.player));
    TF_CHECK(s.failure() == SpellFailReason::SPELL_FAILED_IMMUNE);
    TF_CHECK_EQ(s.damage, 0);
}

// The curse it carried neither kills it on the way nor follows it home.
TF_TEST(creatures_evading_shake_off_periodic_damage) {
    Scene s;
    s.fight();
    TF_CHECK(!s.cast(kCurse).has_value());
    TF_CHECK(s.spells.has_aura(*s.boar, kCurse));
    s.stats.set_health(*s.boar, 1);
    s.damage = 0;
    s.evade(40.0f);  // some 7 s: two ticks of the curse
    TF_CHECK(!s.spells.has_aura(*s.boar, kCurse));
    s.tw.advance(12s);
    TF_CHECK_EQ(s.damage, 0);
    TF_CHECK(s.state().state == AiState::idle);
    TF_CHECK_EQ(s.stats.health(*s.boar), s.stats.max_health(*s.boar));
    TF_CHECK(!s.combat.in_combat(*s.player));
    TF_CHECK(!s.combat.in_combat(*s.boar));
}

TF_TEST(creatures_can_be_attacked_again_after_evading) {
    Scene s;
    s.fight();
    s.evade(10.0f);
    s.tw.advance(8s);
    TF_CHECK(s.state().state == AiState::idle);
    s.stand_next_to_it();
    s.damage = 0;
    TF_CHECK(!s.cast(kCurse).has_value());
    TF_CHECK(s.spells.has_aura(*s.boar, kCurse));
    TF_CHECK(s.combat.start_attack(*s.player, *s.boar));
    TF_CHECK(s.combat.deal_damage(*s.player, *s.boar, 5, DamageSchool::fire, kFireball) > 0);
    s.tw.tick();
    TF_CHECK(s.damage > 0);
    TF_CHECK(s.state().state == AiState::combat);
    TF_CHECK(s.combat.in_combat(*s.player));
}
