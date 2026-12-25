// S43 of odd/tasks/calidad-del-juego.md: creatures obey the controls of 06
// (R16: stunned, feared, asleep or incapacitated they neither move nor attack;
// rooted they do not move) and react to hostile spells that do no damage.
#include "game/core/contracts/s06_spells.hpp"
#include "game/core/contracts/s21_visibility.hpp"
#include "game/core/game_events.hpp"
#include "game/systems/s08_creatures/tests/boss_fixture.hpp"
#include "game/systems/s08_creatures/tests/creatures_fakes.hpp"
#include "tests/tf_test.hpp"

#include <cmath>

using namespace tf;
using namespace tf::s08;
using namespace tf::s08::test;
using namespace std::chrono_literals;

namespace {

constexpr std::uint32_t kWolf = 1, kBoar = 2, kDeer = 3, kHare = 13;
constexpr std::uint32_t kAllHelpless[] = {ISpells::control_stunned, ISpells::control_feared, ISpells::control_asleep,
                                          ISpells::control_incapacitated};
constexpr std::uint32_t kAllHolds[] = {ISpells::control_rooted, ISpells::control_stunned, ISpells::control_feared,
                                       ISpells::control_asleep, ISpells::control_incapacitated};

// --- With fakes: every unit has the control flags the test says ---

class FakeSpells final : public ISpells {
public:
    std::uint32_t flags = 0;
    bool cast(Entity&, std::uint32_t, ObjectGuid) override { return false; }
    bool apply_aura(Entity&, std::uint32_t, ObjectGuid, std::uint32_t) override { return false; }
    void remove_aura(Entity&, std::uint32_t) override {}
    bool has_aura(const Entity&, std::uint32_t) const override { return false; }
    bool knows_spell(const Player&, std::uint32_t) const override { return false; }
    void learn_spell(Player&, std::uint32_t) override {}
    std::int32_t aura_stat_modifier(const Entity&, std::uint8_t) const override { return 0; }
    std::uint32_t control_flags(const Entity&) const override { return flags; }
    std::int32_t speed_pct = 0;
    std::int32_t aura_modifier(const Entity&, AuraModifier kind) const override { return kind == AuraModifier::speed_pct ? speed_pct : 0; }
};

struct ControlFixture : Fixture {
    std::shared_ptr<FakeSpells> spells = std::make_shared<FakeSpells>();
    tf::test::FakeClient client = tw.connect();
    Player* player = nullptr;

    explicit ControlFixture(float player_x) {
        tw.world().services().provide<ISpells>(spells);
        tw.tick();
        player = &tw.spawn_player(client, {.name = "Aldara", .level = 60, .position = {0, player_x, 0, Facing::south}});
    }
    void hit(Creature& c) {
        combat->add_threat(c, *player, 5.0f);
        tw.world().events().publish(DamageDealt{player->guid(), c.guid(), 5, DamageSchool::physical, 0, false});
    }
};

// --- With the real 03, 05, 06, 08 and 21 ---

constexpr std::uint32_t kInterrupt = 7006;     // no aura
constexpr std::uint32_t kIncapacitate = 7007;  // 20 s
constexpr std::uint32_t kCurse = 8002;         // periodic damage
constexpr std::uint32_t kFear = 8005;          // 10 s
constexpr std::uint32_t kStun = 2005;          // 4 s
constexpr std::uint32_t kRoots = 9003;         // 15 s
constexpr std::uint32_t kAreaRoots = 7005;     // around the caster
constexpr std::uint32_t kImmunity = 2008;      // to every harmful spell

struct Scene {
    tf::test::TestWorld tw;
    ICombat& combat = *tw.world().services().get<ICombat>();
    ISpells& spells = *tw.world().services().get<ISpells>();
    IUnitStats& stats = *tw.world().services().get<IUnitStats>();
    tf::test::FakeClient client = tw.connect();
    Player* player = nullptr;
    Creature* creature = nullptr;
    int evasions = 0;
    int damage_to_player = 0;

    Scene(std::uint32_t entry, float away, std::uint8_t level = 60, std::string config = "")
        : tw({"s03_stats", "s05_combat", "s06_spells", "s08_creatures", "s21_movement"}, std::move(config)) {
        tw.tick();
        player = &tw.spawn_player(client, {.name = "Aldara", .class_id = 7, .level = level, .position = {0, 100, 100, Facing::east}});
        tw.world().events().publish(PlayerEnteredWorld{player->guid(), false});
        creature = tw.world().services().get<ICreatures>()->spawn(entry, {0, 100 + away, 100, Facing::south});
        tw.world().events().subscribe<CreatureEvaded>([this](const CreatureEvaded&) { ++evasions; });
        tw.world().events().subscribe<DamageDealt>([this](const DamageDealt& e) { damage_to_player += e.victim == player->guid(); });
        tw.tick();
    }
    CreatureState& state() { return *creature->get<CreatureState>(); }
    // Casts it and waits until it lands.
    void cast(std::uint32_t spell_id) {
        spells.learn_spell(*player, spell_id);
        stats.modify_power(*player, 100000);
        client.take_received();
        client.send(Opcode::CMSG_CAST_SPELL, [&](ByteBuffer& b) {
            b.write_u32(1);
            b.write_u32(spell_id);
            b.write_u64(creature->guid().raw);
            b.write_f32(0.0f);
            b.write_f32(0.0f);
        });
        tw.tick();
        for (int i = 0; i < 100 && spells.is_casting(*player); ++i) tw.tick();
        TF_CHECK(client.count(Opcode::SMSG_SPELL_GO) >= 1u);
        while (auto failed = client.expect(Opcode::SMSG_SPELL_FAILED)) {
            // An interrupt also tells everybody that the cast of its victim failed.
            TF_CHECK(failed->payload.read_u64() != player->guid().raw);
        }
        tw.tick();
    }
    void player_leaves() { tw.world().services().get<IVisibility>()->relocate(*player, {0, 100, 170, Facing::south}); }
    void check_over() {
        TF_CHECK(state().state == AiState::idle);
        TF_CHECK(!combat.in_combat(*player));
        TF_CHECK(!combat.in_combat(*creature));
        TF_CHECK(combat.top_threat(*creature).empty());
    }
};

float distance_between(const Position& a, const Position& b) { return std::hypot(a.x - b.x, a.y - b.y); }

}  // namespace

// 15 s, longer than the 10 s without progress that make it evade (R11).
TF_TEST(creatures_control_stops_a_chase_without_evading) {
    for (const std::uint32_t flag : kAllHolds) {
        ControlFixture f(6.0f);
        Creature& boar = f.spawn(kBoar, 0, 0, 3);
        f.hit(boar);
        f.spells->flags = flag;
        const Position before = boar.position;
        f.tw.advance(15s);
        TF_CHECK(distance_between(boar.position, before) == 0.0f);
        TF_CHECK(f.state(boar).state == AiState::combat);
        TF_CHECK(!f.combat->cleared.contains(boar.guid().raw));
        f.spells->flags = 0;
        f.tw.advance(1000ms);
        TF_CHECK(f.state(boar).state == AiState::combat);
        TF_CHECK(boar.position.x > before.x + 2.0f);  // after the player again
    }
}

TF_TEST(creatures_control_slowed_chases_at_its_slower_speed) {
    auto advanced = [](std::int32_t pct) {
        ControlFixture f(12.0f);
        Creature& boar = f.spawn(kBoar, 0, 0, 3);
        f.hit(boar);
        f.spells->speed_pct = pct;
        const Position before = boar.position;
        f.tw.advance(1000ms);
        return distance_between(boar.position, before);
    };
    const float normal = advanced(0);
    TF_CHECK(normal > 1.0f);
    TF_CHECK(std::abs(advanced(-50) - normal / 2) < 0.1f);
}

TF_TEST(creatures_control_rooted_fights_back_but_helpless_does_not) {
    ControlFixture f(1.0f);
    Creature& boar = f.spawn(kBoar, 0, 0, 3);
    f.spells->flags = ISpells::control_stunned;
    f.hit(boar);
    f.tw.advance(500ms);
    TF_CHECK(f.combat->victim_of(boar).empty());
    f.spells->flags = ISpells::control_rooted;
    f.tw.advance(500ms);
    TF_CHECK(f.combat->victim_of(boar) == f.player->guid());
}

TF_TEST(creatures_control_stops_a_stroll) {
    for (const std::uint32_t flag : kAllHolds) {
        ControlFixture f(10.0f);
        Creature& hare = f.spawn(kHare, 0, 0);
        f.spells->flags = flag;
        f.tw.advance(20s);
        TF_CHECK(hare.position.x == 0.0f && hare.position.y == 0.0f);
        f.spells->flags = 0;
        f.tw.advance(20s);
        TF_CHECK(hare.position.x != 0.0f || hare.position.y != 0.0f);
    }
}

// A helpless creature does not start a fight on its own either.
TF_TEST(creatures_control_helpless_does_not_aggro) {
    for (const std::uint32_t flag : kAllHelpless) {
        ControlFixture f(3.0f);
        f.player->level = 6;
        Creature& wolf = f.spawn(kWolf, 0, 0, 6);
        f.spells->flags = flag;
        f.tw.advance(1000ms);
        TF_CHECK(f.state(wolf).state == AiState::idle);
        f.spells->flags = 0;
        f.tw.advance(500ms);
        TF_CHECK(f.state(wolf).state == AiState::combat);
    }
}

// It runs away when it can, and then everything ends as always (S29).
TF_TEST(creatures_control_passive_flees_once_free) {
    for (const std::uint32_t flag : kAllHolds) {
        ControlFixture f(1.2f);
        Creature& deer = f.spawn(kDeer, 0, 0, 3);
        f.spells->flags = flag;
        f.hit(deer);
        f.tw.advance(8000ms);
        TF_CHECK(f.state(deer).state == AiState::flee);
        TF_CHECK(deer.position.x == 0.0f && deer.position.y == 0.0f);
        f.spells->flags = 0;
        f.tw.advance(5000ms);
        TF_CHECK(f.state(deer).state == AiState::flee);
        TF_CHECK(std::hypot(deer.position.x, deer.position.y) > 10.0f);
        f.tw.advance(1200ms);
        TF_CHECK(f.state(deer).state == AiState::idle);
        TF_CHECK(f.combat->top_threat(deer).empty());
    }
}

TF_TEST(creatures_control_harmless_hostile_spells_provoke) {
    for (const std::uint32_t entry : {kBoar, kDeer, kWolf}) {  // the wolf is gray: it does not attack on its own
        for (const std::uint32_t spell : {kRoots, kFear, kIncapacitate, kCurse, kInterrupt}) {
            Scene s(entry, 4.0f);
            TF_CHECK(s.state().state == AiState::idle);
            s.cast(spell);
            TF_CHECK(s.state().state == (entry == kDeer ? AiState::flee : AiState::combat));
            TF_CHECK(s.combat.in_combat(*s.player));
            TF_CHECK(s.combat.in_combat(*s.creature));
            TF_CHECK(s.combat.top_threat(*s.creature) == s.player->guid());
        }
    }
}

TF_TEST(creatures_control_real_roots_hold_and_the_fight_ends) {
    for (const std::uint32_t entry : {kBoar, kDeer}) {
        Scene s(entry, 4.0f);
        s.cast(kRoots);
        const Position held = s.creature->position;
        s.tw.advance(14s);
        TF_CHECK(s.spells.has_aura(*s.creature, kRoots));
        TF_CHECK(distance_between(s.creature->position, held) == 0.0f);
        TF_CHECK_EQ(s.evasions, 0);
        s.tw.advance(2000ms);
        TF_CHECK(!s.spells.has_aura(*s.creature, kRoots));
        TF_CHECK(distance_between(s.creature->position, held) > 1.0f);
        TF_CHECK_EQ(s.evasions, 0);
        s.player_leaves();
        s.tw.advance(60s);
        s.check_over();
    }
}

// 20 s incapacitated and 10 s feared, next to the player: no evasion and no hits.
TF_TEST(creatures_control_real_helpless_neither_evades_nor_hits) {
    for (const std::uint32_t spell : {kIncapacitate, kFear, kStun}) {
        Scene s(kBoar, 1.2f, 6);  // a level the boar can hit
        s.cast(spell);
        TF_CHECK(s.spells.has_aura(*s.creature, spell));
        while (s.spells.has_aura(*s.creature, spell)) {
            TF_CHECK(s.state().state == AiState::combat);
            TF_CHECK_EQ(s.damage_to_player, 0);
            s.tw.tick();
        }
        TF_CHECK_EQ(s.evasions, 0);
        s.tw.advance(10s);
        TF_CHECK(s.damage_to_player > 0);  // it fights again
        s.player_leaves();
        s.tw.advance(60s);
        s.check_over();
    }
}

// Evading while rooted: the roots fall (R11) and it gets home.
TF_TEST(creatures_control_evading_shakes_off_the_roots) {
    Scene s(kBoar, 4.0f);
    s.cast(kRoots);
    s.state().home.x += 5.0f;
    s.stats.set_health(*s.player, 0);
    s.tw.tick();
    s.tw.tick();
    TF_CHECK_EQ(s.evasions, 1);
    TF_CHECK(s.state().state == AiState::evade);
    TF_CHECK(!s.spells.has_aura(*s.creature, kRoots));
    s.tw.advance(8s);
    s.check_over();
    TF_CHECK(distance_between(s.creature->position, s.state().home) < 5.0f);
}

// The target dies while the creature is helpless: it goes home once it can move.
TF_TEST(creatures_control_helpless_goes_home_when_free) {
    Scene s(kBoar, 4.0f);
    s.cast(kStun);
    TF_CHECK(s.spells.has_aura(*s.creature, kStun));
    s.stats.set_health(*s.player, 0);
    s.tw.advance(1000ms);
    TF_CHECK_EQ(s.evasions, 0);
    s.tw.advance(15s);
    TF_CHECK_EQ(s.evasions, 1);
    s.check_over();
}

// S53 (05 R18): the loot right goes to the first hostile action, damage or not.
TF_TEST(creatures_control_opening_with_a_harmless_spell_gives_the_loot_right) {
    for (const std::uint32_t spell : {kRoots, kFear, kIncapacitate, kStun, kCurse, kInterrupt}) {
        Scene s(kBoar, 4.0f);
        ObjectGuid credited;
        s.tw.world().events().subscribe<CreatureKilled>([&](const CreatureKilled& e) { credited = e.tapped_by; });
        auto other_client = s.tw.connect();
        Player& other = s.tw.spawn_player(other_client, {.name = "Beltran", .level = 60, .position = s.creature->position, .account_id = 2});
        TF_CHECK(s.combat.tapped_by(*s.creature).empty());
        s.cast(spell);
        TF_CHECK(s.combat.tapped_by(*s.creature) == s.player->guid());
        s.combat.deal_damage(other, *s.creature, 100000, DamageSchool::physical, 0);
        TF_CHECK(credited == s.player->guid());  // xp (04), loot (12) and quests (16) go by this
    }
}

// The other way round: a later control does not steal it.
TF_TEST(creatures_control_a_harmless_spell_does_not_steal_the_loot_right) {
    Scene s(kBoar, 4.0f);
    auto other_client = s.tw.connect();
    Player& other = s.tw.spawn_player(other_client, {.name = "Beltran", .level = 60, .position = s.creature->position, .account_id = 2});
    s.combat.deal_damage(other, *s.creature, 1, DamageSchool::physical, 0);
    s.cast(kRoots);
    TF_CHECK(s.combat.tapped_by(*s.creature) == other.guid());
}

// Evading wipes it, and nothing gives it back until the creature is home.
TF_TEST(creatures_control_evading_wipes_the_loot_right_of_a_harmless_spell) {
    Scene s(kBoar, 4.0f);
    s.cast(kRoots);
    TF_CHECK(s.combat.tapped_by(*s.creature) == s.player->guid());
    s.state().home.x += 8.0f;
    s.player_leaves();
    for (int i = 0; i < 1200 && s.evasions == 0; ++i) s.tw.tick();
    TF_CHECK_EQ(s.evasions, 1);
    TF_CHECK(s.state().state == AiState::evade);
    TF_CHECK(s.combat.tapped_by(*s.creature).empty());
    s.player->position = s.creature->position;
    s.spells.cast(*s.player, kRoots, s.creature->guid());
    s.spells.cast(*s.player, kAreaRoots, s.creature->guid());
    TF_CHECK(s.state().state == AiState::evade);
    TF_CHECK(s.combat.tapped_by(*s.creature).empty());
}

// Immune to the spell (an area one: a direct one is refused): no right either.
TF_TEST(creatures_control_an_immune_creature_gives_no_loot_right) {
    Scene s(kBoar, 2.0f);
    s.spells.apply_aura(*s.creature, kImmunity, s.creature->guid());
    s.cast(kAreaRoots);
    TF_CHECK(!s.spells.has_aura(*s.creature, kAreaRoots));
    TF_CHECK(s.combat.tapped_by(*s.creature).empty());
}

// --- Immunity (R16), with the real spells ---

namespace {

constexpr std::uint32_t kSilence = 7511, kSlow = 7920, kSleep = 60011;
constexpr std::uint32_t kBlizzard = 7551;  // periodic damage and a slow
constexpr std::uint32_t kTaunt = 1007;
constexpr std::uint32_t kEveryControl[] = {kStun, kFear, kSleep, kRoots, kSilence, kIncapacitate, kSlow};

std::string without_script(const std::string& name, const char* fields) {
    return boss_config(name, nlohmann::json(), nlohmann::json::parse(fields));
}

bool lands(Scene& s, std::uint32_t spell_id) {
    const bool applied = s.spells.apply_aura(*s.creature, spell_id, s.player->guid(), 0);
    TF_CHECK_EQ(applied, s.spells.has_aura(*s.creature, spell_id));
    s.spells.remove_aura(*s.creature, spell_id);
    return applied;
}

}  // namespace

TF_TEST(creatures_bosses_are_immune_to_every_control) {
    Scene s(kBoss, 12.0f, 60, without_script("s08_immune_boss", "{}"));
    for (const auto spell_id : kEveryControl) TF_CHECK(!lands(s, spell_id));
    TF_CHECK_EQ(s.spells.control_flags(*s.creature), 0u);
    TF_CHECK(lands(s, kCurse));  // the rest does work on it

    // Of a spell that hurts and slows, only the slow is lost.
    TF_CHECK(s.spells.apply_aura(*s.creature, kBlizzard, s.player->guid(), 0));
    TF_CHECK_EQ(s.spells.aura_modifier(*s.creature, ISpells::AuraModifier::speed_pct), 0);
}

TF_TEST(creatures_normal_ones_are_not_immune) {
    Scene s(kBoar, 12.0f);
    for (const auto spell_id : kEveryControl) TF_CHECK(lands(s, spell_id));
    TF_CHECK(s.spells.apply_aura(*s.creature, kBlizzard, s.player->guid(), 0));
    TF_CHECK(s.spells.aura_modifier(*s.creature, ISpells::AuraModifier::speed_pct) < 0);
}

TF_TEST(creatures_template_says_its_own_immunities) {
    Scene weak(kBoss, 12.0f, 60, without_script("s08_immune_none", R"({"immune_to": []})"));
    for (const auto spell_id : kEveryControl) TF_CHECK(lands(weak, spell_id));

    Scene steady(kBoss, 12.0f, 60, without_script("s08_immune_some", R"({"rank": 0, "immune_to": ["STUN", "SLOW"]})"));
    for (const auto spell_id : kEveryControl) TF_CHECK_EQ(lands(steady, spell_id), spell_id != kStun && spell_id != kSlow);
}

TF_TEST(creatures_boss_control_fails_as_immune_and_costs_nothing) {
    Scene s(kBoss, 12.0f, 60, without_script("s08_immune_cast", "{}"));
    s.spells.learn_spell(*s.player, kRoots);
    s.stats.modify_power(*s.player, 100000);
    const auto mana = s.stats.power(*s.player);
    s.client.take_received();
    s.client.send(Opcode::CMSG_CAST_SPELL, [&](ByteBuffer& b) {
        b.write_u32(1);
        b.write_u32(kRoots);
        b.write_u64(s.creature->guid().raw);
        b.write_f32(0.0f);
        b.write_f32(0.0f);
    });
    s.tw.tick();
    TF_CHECK_EQ(s.client.count(Opcode::SMSG_SPELL_FAILED), 1u);
    TF_CHECK(!s.spells.is_casting(*s.player));
    TF_CHECK_EQ(s.stats.power(*s.player), mana);
}

// The scripts count on both: the cut of a cast, and the tank that holds it.
TF_TEST(creatures_bosses_are_still_interrupted_and_taunted) {
    constexpr std::uint32_t kFireball = 60007;  // 2 s, interruptible
    Scene s(kBoss, 6.0f, 60, without_script("s08_immune_interrupt", "{}"));
    TF_CHECK(s.spells.cast(*s.creature, kFireball, s.player->guid()));
    TF_CHECK(s.spells.is_casting(*s.creature));
    s.cast(kInterrupt);
    TF_CHECK(!s.spells.is_casting(*s.creature));

    auto client = s.tw.connect();
    Player& tank = s.tw.spawn_player(client, {.name = "Bran", .class_id = 1, .level = 60, .position = {0, 104.5f, 100, Facing::east}, .account_id = 2});
    s.tw.world().events().publish(PlayerEnteredWorld{tank.guid(), false});
    s.combat.add_threat(*s.creature, *s.player, 500.0f);
    TF_CHECK(s.combat.top_threat(*s.creature) == s.player->guid());
    TF_CHECK(s.spells.cast(tank, kTaunt, s.creature->guid()));
    s.tw.tick();
    TF_CHECK(s.combat.top_threat(*s.creature) == tank.guid());
}
