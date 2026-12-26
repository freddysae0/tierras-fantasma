// System 05 inside a TestWorld: opcodes, auto attack, range, damage, threat,
// tap, combat state, death and PvP (docs/sistemas/05-combate.md).
#include "game/systems/s05_combat/tests/fakes.hpp"

#include "game/core/contracts/s06_spells.hpp"
#include "tests/tf_test.hpp"

using namespace tf;
using namespace tf::s05::test;

namespace {

struct DamageLog {
    std::uint64_t attacker = 0, victim = 0;
    std::uint32_t spell_id = 0, amount = 0;
    std::uint8_t school = 0, hit_result = 0, critical = 0;
    std::uint32_t blocked = 0, overkill = 0;
};

DamageLog read_damage_log(Packet& p) {
    DamageLog d;
    d.attacker = p.payload.read_u64().value_or(0);
    d.victim = p.payload.read_u64().value_or(0);
    d.spell_id = p.payload.read_u32().value_or(0);
    d.amount = p.payload.read_u32().value_or(0);
    d.school = p.payload.read_u8().value_or(0);
    d.hit_result = p.payload.read_u8().value_or(0);
    d.critical = p.payload.read_u8().value_or(0);
    d.blocked = p.payload.read_u32().value_or(0);
    d.overkill = p.payload.read_u32().value_or(0);
    return d;
}

std::uint8_t read_u8(Packet& p) { return p.payload.read_u8().value_or(0xFF); }

void attack(tf::test::FakeClient& client, ObjectGuid target, bool ranged = false) {
    client.send(Opcode::CMSG_ATTACK_START, [&](ByteBuffer& b) {
        b.write_u64(target.raw);
        b.write_u8(ranged ? 1 : 0);
    });
}

void select(tf::test::FakeClient& client, ObjectGuid target) {
    client.send(Opcode::CMSG_SET_SELECTION, [&](ByteBuffer& b) { b.write_u64(target.raw); });
}

}  // namespace

TF_TEST(combat_selection_valid_unknown_and_rate_limited) {
    CombatFixture f;
    auto client = f.tw.connect();
    Player& player = f.spawn_player(client, "Aldara");
    Creature& wolf = f.spawn_creature(5, 0);
    Creature& bear = f.spawn_creature(6, 0);

    select(client, wolf.guid());
    f.tw.tick();
    TF_CHECK(f.combat().selection(player) == wolf.guid());

    select(client, ObjectGuid::make(GuidType::creature, 999));  // does not exist
    f.tw.tick();
    TF_CHECK(f.combat().selection(player) == wolf.guid());

    select(client, ObjectGuid{});  // 0 clears
    f.tw.tick();
    TF_CHECK(f.combat().selection(player).empty());

    // Same second: 4 accepted in total (3 above + 1), the 5th dropped.
    select(client, bear.guid());
    select(client, wolf.guid());
    f.tw.tick();
    TF_CHECK(f.combat().selection(player) == bear.guid());
    f.tw.advance(std::chrono::milliseconds(1000));
    select(client, wolf.guid());
    f.tw.tick();
    TF_CHECK(f.combat().selection(player) == wolf.guid());
}

TF_TEST(combat_resistances_only_stop_their_school) {
    CombatFixture f;
    auto client = f.tw.connect();
    Player& player = f.spawn_player(client, "Aldara");
    player.level = 10;
    Creature& wolf = f.spawn_creature(1, 0);
    f.stats->of(wolf).derived.resistances[static_cast<std::size_t>(DamageSchool::fire) - 1] = 25;
    TF_CHECK_EQ(f.combat().deal_damage(player, wolf, 100, DamageSchool::fire, 77), 62u);  // 37.5 % less
    TF_CHECK_EQ(f.combat().deal_damage(player, wolf, 100, DamageSchool::frost, 77), 100u);
    TF_CHECK_EQ(f.combat().deal_damage(player, wolf, 100, DamageSchool::physical, 77), 100u);
    TF_CHECK_EQ(f.combat().deal_damage(player, wolf, 1, DamageSchool::fire, 77), 1u);  // R9: never less than 1
}

TF_TEST(combat_auto_attack_swings_by_weapon_speed) {
    CombatFixture f;
    f.give_weapon(14, 10, 10, 2000);
    auto client = f.tw.connect();
    Player& player = f.spawn_player(client, "Aldara");
    Creature& wolf = f.spawn_creature(1.0f, 0);
    int damage_events = 0;
    f.tw.world().events().subscribe<DamageDealt>([&](const DamageDealt&) { ++damage_events; });

    attack(client, wolf.guid());
    f.tw.tick();
    TF_CHECK_EQ(client.count(Opcode::SMSG_ATTACK_START), 1u);
    TF_CHECK(f.combat().victim_of(player) == wolf.guid());
    TF_CHECK(f.combat().selection(player) == wolf.guid());

    // Spamming the opcode never swings faster (anti-cheat).
    for (int i = 0; i < 199; ++i) {
        attack(client, wolf.guid());
        f.tw.tick();
    }
    // 10 s: swings at 0.05, 2.05, 4.05, 6.05 and 8.05 s.
    TF_CHECK_EQ(client.count(Opcode::SMSG_DAMAGE_LOG), 5u);
    TF_CHECK_EQ(client.count(Opcode::SMSG_ATTACK_START), 1u);
    TF_CHECK_EQ(damage_events, 5);
    TF_CHECK_EQ(f.stats->of(wolf).health, 100000u - 50u);

    client.send(Opcode::CMSG_ATTACK_STOP);
    f.tw.advance(std::chrono::milliseconds(4000));
    TF_CHECK_EQ(client.count(Opcode::SMSG_ATTACK_STOP), 1u);
    TF_CHECK_EQ(client.count(Opcode::SMSG_DAMAGE_LOG), 5u);
}

TF_TEST(combat_auto_attack_waits_out_of_range_without_storing_swings) {
    CombatFixture f;
    f.give_weapon(14, 10, 10, 2000);
    auto client = f.tw.connect();
    f.spawn_player(client, "Aldara");
    Creature& wolf = f.spawn_creature(5.0f, 0);

    attack(client, wolf.guid());
    f.tw.advance(std::chrono::milliseconds(3000));
    TF_CHECK_EQ(client.count(Opcode::SMSG_DAMAGE_LOG), 0u);
    // One NOT_IN_RANGE per second at most: at 0.05, 1.05 and 2.05 s.
    TF_CHECK_EQ(client.count(Opcode::SMSG_ATTACK_SWING_ERROR), 3u);
    auto error = client.expect(Opcode::SMSG_ATTACK_SWING_ERROR);
    TF_CHECK(error && read_u8(*error) == static_cast<std::uint8_t>(AttackSwingError::SWING_NOT_IN_RANGE));

    wolf.position.x = 1.0f;  // back in range: one swing, not the ones it "missed"
    f.tw.tick();
    TF_CHECK_EQ(client.count(Opcode::SMSG_DAMAGE_LOG), 1u);
    f.tw.advance(std::chrono::milliseconds(1500));
    TF_CHECK_EQ(client.count(Opcode::SMSG_DAMAGE_LOG), 1u);
}

// Case 1 of the spec: radii 0.35, centres 1.50 apart = 0.80 edge to edge.
TF_TEST(combat_melee_range_edge_to_edge) {
    CombatFixture f;
    auto client = f.tw.connect();
    f.spawn_player(client, "Aldara");
    Creature& in_range = f.spawn_creature(1.50f, 0);
    attack(client, in_range.guid());
    f.tw.tick();
    TF_CHECK_EQ(client.count(Opcode::SMSG_DAMAGE_LOG), 1u);

    auto other = f.tw.connect();
    f.spawn_player(other, "Bran");
    Creature& out = f.spawn_creature(1.51f, 0);
    attack(other, out.guid());
    f.tw.tick();
    TF_CHECK_EQ(other.count(Opcode::SMSG_ATTACK_SWING_ERROR), 1u);

    // A big creature (radius 0.8) is reached from 1.95 between centres, also diagonally.
    auto third = f.tw.connect();
    f.spawn_player(third, "Cora");
    Creature& big = f.spawn_creature(1.95f * 0.6f, 1.95f * 0.8f);
    big.radius = 0.8f;
    attack(third, big.guid());
    f.tw.tick();
    TF_CHECK_EQ(third.count(Opcode::SMSG_ATTACK_SWING_ERROR), 0u);
}

TF_TEST(combat_damage_log_fields_and_armor) {
    CombatFixture f;
    f.give_weapon(14, 100, 100, 2000);
    auto client = f.tw.connect();
    Player& player = f.spawn_player(client, "Aldara", 0.0f, 20);
    Creature& wolf = f.spawn_creature(1.0f, 0);
    f.stats->of(wolf).armor = 1000;  // 32.3 % against level 20

    attack(client, wolf.guid());
    f.tw.tick();
    auto packet = client.expect(Opcode::SMSG_DAMAGE_LOG);
    TF_CHECK(packet.has_value());
    if (!packet) return;
    const auto log = read_damage_log(*packet);
    TF_CHECK_EQ(log.attacker, player.guid().raw);
    TF_CHECK_EQ(log.victim, wolf.guid().raw);
    TF_CHECK_EQ(log.spell_id, 0u);
    TF_CHECK_EQ(log.amount, 67u);  // floor(100 * (1 - 1000 / 3100))
    TF_CHECK_EQ(log.school, static_cast<std::uint8_t>(DamageSchool::physical));
    TF_CHECK_EQ(log.hit_result, static_cast<std::uint8_t>(AttackHitResult::HIT_NORMAL));
    TF_CHECK_EQ(log.critical, 0);
}

TF_TEST(combat_weapon_damage_unarmed_and_ranged) {
    CombatFixture f;
    auto client = f.tw.connect();
    f.spawn_player(client, "Aldara");
    Creature& wolf = f.spawn_creature(1.0f, 0);
    attack(client, wolf.guid());
    f.tw.tick();
    auto packet = client.expect(Opcode::SMSG_DAMAGE_LOG);  // unarmed: 1-2
    TF_CHECK(packet && read_damage_log(*packet).amount >= 1 && read_damage_log(*packet).amount <= 2);

    // Auto shot without a ranged weapon is refused; with one, it reaches 9 tiles.
    auto archer = f.tw.connect();
    f.spawn_player(archer, "Bran");
    Creature& deer = f.spawn_creature(9.0f, 0);
    attack(archer, deer.guid(), true);
    f.tw.tick();
    auto error = archer.expect(Opcode::SMSG_ATTACK_SWING_ERROR);
    TF_CHECK(error && read_u8(*error) == static_cast<std::uint8_t>(AttackSwingError::SWING_NO_RANGED_WEAPON));

    f.give_weapon(16, 20, 20, 2800);
    attack(archer, deer.guid(), true);
    f.tw.tick();
    auto shot = archer.expect(Opcode::SMSG_DAMAGE_LOG);
    TF_CHECK(shot.has_value());
    if (shot) TF_CHECK_EQ(read_damage_log(*shot).amount, 20u);
}

TF_TEST(combat_kill_creature_publishes_creature_killed_with_tap) {
    CombatFixture f;
    auto a_client = f.tw.connect();
    auto b_client = f.tw.connect();
    Player& a = f.spawn_player(a_client, "Aldara");
    Player& b = f.spawn_player(b_client, "Bran");
    Creature& wolf = f.spawn_creature(1.0f, 0, 3, 100);
    std::vector<CreatureKilled> killed;
    f.tw.world().events().subscribe<CreatureKilled>([&](const CreatureKilled& e) { killed.push_back(e); });

    f.combat().deal_damage(a, wolf, 10, DamageSchool::physical, 0);
    TF_CHECK(f.combat().tapped_by(wolf) == a.guid());
    f.combat().deal_damage(b, wolf, 500, DamageSchool::fire, 77);
    TF_CHECK_EQ(killed.size(), 1u);
    if (!killed.empty()) {
        TF_CHECK(killed[0].creature == wolf.guid());
        TF_CHECK(killed[0].killer == b.guid());
        TF_CHECK(killed[0].tapped_by == a.guid());  // A hit first: xp and loot are A's
        TF_CHECK_EQ(killed[0].entry, 42u);
        TF_CHECK_EQ(static_cast<int>(killed[0].level), 3);
    }
    auto log = b_client.take_received();
    // Overkill in the last damage log: 90 health left, 500 dealt.
    DamageLog last;
    for (auto& p : log) {
        if (p.opcode == Opcode::SMSG_DAMAGE_LOG) last = read_damage_log(p);
    }
    TF_CHECK_EQ(last.amount, 500u);
    TF_CHECK_EQ(last.overkill, 410u);
    TF_CHECK_EQ(last.spell_id, 77u);
    TF_CHECK(f.combat().top_threat(wolf).empty());
}

TF_TEST(combat_tap_cleared_on_evade) {
    CombatFixture f;
    auto client = f.tw.connect();
    Player& a = f.spawn_player(client, "Aldara");
    Creature& wolf = f.spawn_creature(1.0f, 0);
    f.combat().deal_damage(a, wolf, 10, DamageSchool::physical, 0);
    TF_CHECK(f.combat().tapped_by(wolf) == a.guid());
    TF_CHECK(f.combat().top_threat(wolf) == a.guid());
    f.combat().clear_threat(wolf);  // 08: the creature evades
    TF_CHECK(f.combat().tapped_by(wolf).empty());
    TF_CHECK(f.combat().top_threat(wolf).empty());
}

TF_TEST(combat_kill_player_calls_death_and_stops_attacks) {
    CombatFixture f;
    auto client = f.tw.connect();
    Player& player = f.spawn_player(client, "Aldara");
    Creature& wolf = f.spawn_creature(1.0f, 0);
    f.stats->of(player).health = 30;

    TF_CHECK(f.combat().start_attack(wolf, player));
    TF_CHECK(f.combat().top_threat(wolf) == player.guid());  // attacking = on its table
    TF_CHECK(f.combat().in_combat(player));
    f.combat().deal_damage(wolf, player, 100, DamageSchool::physical, 0);
    TF_CHECK_EQ(f.death->kills.size(), 1u);
    if (!f.death->kills.empty()) {
        TF_CHECK(f.death->kills[0].player == player.guid());
        TF_CHECK(f.death->kills[0].killer == wolf.guid());
    }
    TF_CHECK(f.combat().victim_of(wolf).empty());
    TF_CHECK(f.combat().top_threat(wolf).empty());
    TF_CHECK(!f.combat().in_combat(player));
    TF_CHECK(client.count(Opcode::SMSG_ATTACK_STOP) >= 1u);
}

TF_TEST(combat_state_enters_and_leaves_after_5_seconds) {
    CombatFixture f;
    auto client = f.tw.connect();
    Player& player = f.spawn_player(client, "Aldara");
    Creature& wolf = f.spawn_creature(1.0f, 0, 1, 50);
    int entered = 0, left = 0;
    f.tw.world().events().subscribe<EnteredCombat>([&](const EnteredCombat& e) { entered += e.entity == player.guid(); });
    f.tw.world().events().subscribe<LeftCombat>([&](const LeftCombat& e) { left += e.entity == player.guid(); });

    f.combat().deal_damage(player, wolf, 10, DamageSchool::physical, 0);
    TF_CHECK(f.combat().in_combat(player));
    TF_CHECK(f.combat().in_combat(wolf));
    TF_CHECK_EQ(entered, 1);
    auto state = client.expect(Opcode::SMSG_COMBAT_STATE);
    TF_CHECK(state && read_u8(*state) == 1);

    // On the wolf's threat table: still in combat after 5 s.
    f.tw.advance(std::chrono::milliseconds(6000));
    TF_CHECK(f.combat().in_combat(player));

    f.combat().deal_damage(player, wolf, 100, DamageSchool::physical, 0);  // kills it
    f.tw.advance(std::chrono::milliseconds(4900));
    TF_CHECK(f.combat().in_combat(player));
    f.tw.advance(std::chrono::milliseconds(200));
    TF_CHECK(!f.combat().in_combat(player));
    TF_CHECK_EQ(left, 1);
    auto out = client.expect(Opcode::SMSG_COMBAT_STATE);
    TF_CHECK(out && read_u8(*out) == 0);
}

// A blow that kills and also adds threat (the ones of warriors and paladins):
// the corpse hates nobody, or its killer would stay in combat until it is gone.
TF_TEST(combat_a_corpse_keeps_nobody_in_combat) {
    CombatFixture f;
    auto client = f.tw.connect();
    Player& player = f.spawn_player(client, "Guerrera", 9.3f);
    Creature& boar = f.spawn_creature(10.0f, 0);
    f.combat().deal_damage(player, boar, 1'000'000, DamageSchool::physical, 0, false, true);
    TF_CHECK(!f.tw.world().services().get<IUnitStats>()->is_alive(boar));
    f.combat().add_threat(boar, player, 50);
    TF_CHECK(f.combat().top_threat(boar).empty());
    f.tw.advance(std::chrono::milliseconds(6000));
    TF_CHECK(!f.combat().in_combat(player));
}

// Case 17: tank 1000; a mage 8 tiles away needs > 1300, a melee rogue > 1100.
TF_TEST(combat_threat_switch_needs_110_or_130_percent) {
    CombatFixture f;
    auto c1 = f.tw.connect();
    auto c2 = f.tw.connect();
    auto c3 = f.tw.connect();
    Player& tank = f.spawn_player(c1, "Tanque", 9.3f);
    Player& mage = f.spawn_player(c2, "Maga", 1.3f);
    Player& rogue = f.spawn_player(c3, "Picaro", 9.3f);
    Creature& boar = f.spawn_creature(10.0f, 0);  // tank and rogue in melee, mage at ~8

    f.combat().add_threat(boar, tank, 1000);
    TF_CHECK(f.combat().top_threat(boar) == tank.guid());
    f.combat().add_threat(boar, mage, 1250);
    TF_CHECK(f.combat().top_threat(boar) == tank.guid());
    f.combat().add_threat(boar, mage, 51);  // 1301
    TF_CHECK(f.combat().top_threat(boar) == mage.guid());

    Creature& other = f.spawn_creature(10.0f, 0);
    f.combat().add_threat(other, tank, 1000);
    f.combat().add_threat(other, rogue, 1100);
    TF_CHECK(f.combat().top_threat(other) == tank.guid());
    f.combat().add_threat(other, rogue, 1);  // 1101
    TF_CHECK(f.combat().top_threat(other) == rogue.guid());
    TF_CHECK(f.combat().threat(other, rogue.guid()) == 1101.0f);
}

// MOD_THREAT_PCT (the defensive stances): +50 % on the threat its owner makes.
TF_TEST(combat_threat_auras_change_what_the_owner_makes) {
    struct Stance final : ISpells {
        ObjectGuid owner;
        bool cast(Entity&, std::uint32_t, ObjectGuid) override { return false; }
        bool apply_aura(Entity&, std::uint32_t, ObjectGuid, std::uint32_t) override { return false; }
        void remove_aura(Entity&, std::uint32_t) override {}
        bool has_aura(const Entity&, std::uint32_t) const override { return false; }
        bool knows_spell(const Player&, std::uint32_t) const override { return false; }
        void learn_spell(Player&, std::uint32_t) override {}
        std::int32_t aura_stat_modifier(const Entity&, std::uint8_t) const override { return 0; }
        std::int32_t aura_modifier(const Entity& unit, AuraModifier kind) const override {
            return kind == AuraModifier::threat_pct && unit.guid() == owner ? 50 : 0;
        }
    };
    CombatFixture f;
    auto c1 = f.tw.connect();
    auto c2 = f.tw.connect();
    Player& tank = f.spawn_player(c1, "Tanque", 9.3f);
    Player& rogue = f.spawn_player(c2, "Picaro", 9.3f);
    Creature& boar = f.spawn_creature(10.0f, 0);
    auto stance = std::make_shared<Stance>();
    stance->owner = tank.guid();
    f.tw.world().services().provide<ISpells>(stance);
    f.combat().add_threat(boar, tank, 100);
    f.combat().add_threat(boar, rogue, 100);
    TF_CHECK_EQ(f.combat().threat(boar, tank.guid()), 150.0f);
    TF_CHECK_EQ(f.combat().threat(boar, rogue.guid()), 100.0f);
}

// Case 18: healing 1000 with two creatures fighting the healed: +250 on each.
TF_TEST(combat_threat_from_healing_is_split) {
    CombatFixture f;
    auto c1 = f.tw.connect();
    auto c2 = f.tw.connect();
    Player& tank = f.spawn_player(c1, "Tanque");
    Player& healer = f.spawn_player(c2, "Sanadora", -3.0f);
    f.stats->of(tank).max_health = 5000;
    f.stats->of(tank).health = 1000;
    Creature& a = f.spawn_creature(1.0f, 0);
    Creature& b = f.spawn_creature(1.0f, 1.0f);
    f.combat().add_threat(a, tank, 10);
    f.combat().add_threat(b, tank, 10);

    TF_CHECK_EQ(f.combat().heal(healer, tank, 1000, 5), 1000u);
    TF_CHECK(f.combat().threat(a, healer.guid()) == 250.0f);
    TF_CHECK(f.combat().threat(b, healer.guid()) == 250.0f);
    TF_CHECK(f.combat().in_combat(healer));
}

TF_TEST(combat_pvp_by_zone_with_novice_protection) {
    CombatFixture f;
    auto c1 = f.tw.connect();
    auto c2 = f.tw.connect();
    auto c3 = f.tw.connect();
    auto c4 = f.tw.connect();
    Player& seal = f.spawn_player(c1, "Sello", 0.0f, 15, Faction::seal);
    Player& veil = f.spawn_player(c2, "Velo", 1.0f, 15, Faction::veil);
    Player& novice = f.spawn_player(c3, "Novato", 1.0f, 9, Faction::veil);
    Player& friend_ = f.spawn_player(c4, "Amigo", 1.0f, 15, Faction::seal);

    TF_CHECK(f.combat().can_attack(seal, veil));
    TF_CHECK(!f.combat().can_attack(seal, novice));   // below level 10: never by zone
    TF_CHECK(!f.combat().can_attack(novice, seal));
    TF_CHECK(!f.combat().can_attack(seal, friend_));  // no friendly fire
    f.zones->pvp = false;
    TF_CHECK(!f.combat().can_attack(seal, veil));     // the zone forbids it
    f.zones->pvp = true;

    attack(c1, friend_.guid());
    f.tw.tick();
    auto error = c1.expect(Opcode::SMSG_ATTACK_SWING_ERROR);
    TF_CHECK(error && read_u8(*error) == static_cast<std::uint8_t>(AttackSwingError::SWING_CANT_ATTACK));

    // Creatures: monsters are fair game, same-faction NPCs are not.
    Creature& guard = f.spawn_creature(1.0f, 0);
    guard.faction = Faction::seal;
    TF_CHECK(!f.combat().can_attack(seal, guard));
    TF_CHECK(f.combat().can_attack(veil, guard));
}

TF_TEST(combat_pvp_needs_the_zones_system) {
    tf::test::TestWorld tw({"s05_combat"});
    auto c1 = tw.connect();
    auto c2 = tw.connect();
    Player& a = tw.spawn_player(c1, {.name = "Sello", .level = 20, .faction = Faction::seal});
    Player& b = tw.spawn_player(c2, {.name = "Velo", .level = 20, .faction = Faction::veil});
    auto* combat = tw.world().services().get<ICombat>();
    TF_CHECK(combat && !combat->can_attack(a, b));
}

TF_TEST(combat_dead_target_and_leaving_world) {
    CombatFixture f;
    auto client = f.tw.connect();
    Player& player = f.spawn_player(client, "Aldara");
    Creature& wolf = f.spawn_creature(1.0f, 0);
    f.stats->of(wolf).health = 0;
    attack(client, wolf.guid());
    f.tw.tick();
    auto error = client.expect(Opcode::SMSG_ATTACK_SWING_ERROR);
    TF_CHECK(error && read_u8(*error) == static_cast<std::uint8_t>(AttackSwingError::SWING_DEAD_TARGET));

    Creature& boar = f.spawn_creature(1.0f, 0);
    f.combat().start_attack(boar, player);
    TF_CHECK(f.combat().top_threat(boar) == player.guid());
    f.tw.world().events().publish(PlayerLeavingWorld{player.guid()});
    TF_CHECK(f.combat().top_threat(boar).empty());
    TF_CHECK(f.combat().victim_of(boar).empty());
}
