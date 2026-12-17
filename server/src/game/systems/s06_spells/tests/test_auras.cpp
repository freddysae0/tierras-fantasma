// S3, S4: aura rules, periodic ticks, controls, diminishing returns, shields,
// dispels, death and cancelling (cases 8-19 and 21 of the spec).
#include "game/systems/s06_spells/tests/spells_fixture.hpp"

using namespace tf;
using namespace tf::test;
using namespace tf::test::s06;
using std::chrono::milliseconds;

TF_TEST(spells_aura_periodic_ticks_and_refresh_case_8) {
    SpellsWorld sw;
    Creature& priest = sw.creature(0.0f);
    Creature& target = sw.creature(2.0f);
    auto& sp = sw.spells();

    TF_CHECK(sp.apply_aura(target, 102, priest.guid()));  // 5 per tick, every 3 s, 18 s
    sw.tw.advance(milliseconds(2950));
    TF_CHECK_EQ(sw.stats->of(target).health, 1000);  // first tick at 3 s, not before
    sw.tw.advance(milliseconds(100));
    TF_CHECK_EQ(sw.stats->of(target).health, 995);

    sw.tw.advance(milliseconds(15000));  // t = 18 s: 6 ticks in all
    TF_CHECK_EQ(sw.stats->of(target).health, 970);
    sw.tw.advance(milliseconds(5000));
    TF_CHECK(!sp.has_aura(target, 102));
    TF_CHECK_EQ(sw.stats->of(target).health, 970);

    // Refresh at 10 s: the 12 s tick is kept and the duration starts again.
    Creature& other = sw.creature(3.0f);
    sp.apply_aura(other, 102, priest.guid());
    sw.tw.advance(milliseconds(10000));
    TF_CHECK_EQ(sw.stats->of(other).health, 985);  // 3, 6, 9
    sp.apply_aura(other, 102, priest.guid());
    sw.tw.advance(milliseconds(2100));
    TF_CHECK_EQ(sw.stats->of(other).health, 980);  // 12
    sw.tw.advance(milliseconds(16000));             // until 28 s: 15, 18, 21, 24, 27
    TF_CHECK_EQ(sw.stats->of(other).health, 955);
    TF_CHECK(!sp.has_aura(other, 102));
}

TF_TEST(spells_aura_periodic_of_two_casters_coexist_case_9) {
    SpellsWorld sw;
    Creature& a = sw.creature(0.0f);
    Creature& b = sw.creature(1.0f);
    Creature& target = sw.creature(2.0f);
    sw.spells().apply_aura(target, 102, a.guid());
    sw.spells().apply_aura(target, 102, b.guid());
    TF_CHECK_EQ(target.get<spells::AuraState>()->auras.size(), 2u);
}

TF_TEST(spells_aura_exclusive_group_case_10) {
    SpellsWorld sw;
    Creature& caster = sw.creature(0.0f);
    Creature& target = sw.creature(1.0f);
    auto& sp = sw.spells();
    TF_CHECK(sp.apply_aura(target, 104, caster.guid()));   // +10 stamina
    TF_CHECK(!sp.apply_aura(target, 105, caster.guid()));  // +5 arrives later: rejected
    TF_CHECK_EQ(sp.aura_stat_modifier(target, static_cast<std::uint8_t>(Stat::stamina)), 10);
    Creature& other = sw.creature(2.0f);
    sp.apply_aura(other, 105, caster.guid());
    TF_CHECK(sp.apply_aura(other, 104, caster.guid()));  // the stronger replaces it
    TF_CHECK(!sp.has_aura(other, 105));
    TF_CHECK_EQ(sp.aura_stat_modifier(other, static_cast<std::uint8_t>(Stat::stamina)), 10);
    TF_CHECK(sw.stats->of(other).recalculations >= 1u);
}

TF_TEST(spells_aura_stacks_case_11) {
    SpellsWorld sw;
    Creature& caster = sw.creature(0.0f);
    Creature& target = sw.creature(1.0f);
    for (int i = 0; i < 4; ++i) {
        sw.spells().apply_aura(target, 106, caster.guid());
        sw.tw.advance(milliseconds(1000));
    }
    const auto& aura = target.get<spells::AuraState>()->auras.at(0);
    TF_CHECK_EQ(aura.stacks, 3);
    TF_CHECK_EQ(aura.expires_at, sw.tw.world().now_ms() - 1000 + 10000);
    TF_CHECK_EQ(sw.spells().aura_modifier(target, ISpells::AuraModifier::damage_taken_pct), 6);
}

TF_TEST(spells_aura_limit_of_32_case_12) {
    SpellsWorld sw;
    Creature& target = sw.creature(0.0f);
    std::vector<Creature*> casters;
    for (int i = 0; i < 32; ++i) {
        casters.push_back(&sw.creature(1.0f));
        sw.spells().apply_aura(target, 102, casters.back()->guid());
        sw.tw.tick();
    }
    TF_CHECK_EQ(target.get<spells::AuraState>()->auras.size(), 32u);
    const ObjectGuid oldest = casters.front()->guid();
    Creature& late = sw.creature(1.0f);
    TF_CHECK(sw.spells().apply_aura(target, 102, late.guid()));
    const auto& auras = target.get<spells::AuraState>()->auras;
    TF_CHECK_EQ(auras.size(), 32u);
    TF_CHECK(std::none_of(auras.begin(), auras.end(), [&](const spells::Aura& a) { return a.caster == oldest; }));
}

TF_TEST(spells_aura_sleep_breaks_on_damage_fear_at_10_percent_case_13) {
    SpellsWorld sw;
    Creature& caster = sw.creature(0.0f);
    Creature& sleeper = sw.creature(1.0f);
    Creature& scared = sw.creature(2.0f);
    auto& sp = sw.spells();
    sp.apply_aura(sleeper, 109, caster.guid());
    sw.combat->deal_damage(caster, sleeper, 1, DamageSchool::physical, 0);
    TF_CHECK(!sp.has_aura(sleeper, 109));

    sp.apply_aura(scared, 110, caster.guid());
    TF_CHECK(sp.control_flags(scared) & ISpells::control_feared);
    sw.combat->deal_damage(caster, scared, 60, DamageSchool::physical, 0);
    TF_CHECK(sp.has_aura(scared, 110));
    sw.combat->deal_damage(caster, scared, 40, DamageSchool::physical, 0);  // 100 = 10 % of 1000
    TF_CHECK(!sp.has_aura(scared, 110));
}

TF_TEST(spells_aura_fear_moves_the_unit) {
    SpellsWorld sw;
    Creature& caster = sw.creature(0.0f);
    Creature& scared = sw.creature(2.0f);
    sw.spells().apply_aura(scared, 110, caster.guid());
    const Position before = scared.position;
    sw.tw.advance(milliseconds(1100));
    TF_CHECK(scared.position.x != before.x || scared.position.y != before.y);
}

TF_TEST(spells_dr_three_stuns_then_immune_and_reset_case_14) {
    SpellsWorld sw;
    auto a = sw.tw.connect();
    auto b = sw.tw.connect();
    Player& attacker = sw.mage(a, "Aldara");
    Player& victim = sw.mage(b, "Bran", 2.0f, 1, Faction::veil);
    auto& sp = sw.spells();
    auto stun_duration = [&] {
        const auto& auras = victim.get<spells::AuraState>()->auras;
        auto it = std::find_if(auras.begin(), auras.end(), [](const spells::Aura& x) { return x.spell->spell_id == 107; });
        return it == auras.end() ? 0u : it->duration_ms;
    };
    TF_CHECK(sp.apply_aura(victim, 107, attacker.guid()));
    TF_CHECK_EQ(stun_duration(), 4000u);
    sp.remove_aura(victim, 107);
    sw.tw.advance(milliseconds(3000));
    TF_CHECK(sp.apply_aura(victim, 107, attacker.guid()));
    TF_CHECK_EQ(stun_duration(), 2000u);
    sp.remove_aura(victim, 107);
    sw.tw.advance(milliseconds(3000));
    TF_CHECK(sp.apply_aura(victim, 107, attacker.guid()));
    TF_CHECK_EQ(stun_duration(), 1000u);
    sp.remove_aura(victim, 107);
    TF_CHECK(!sp.apply_aura(victim, 107, attacker.guid()));  // immune
    sw.tw.advance(milliseconds(18000));
    TF_CHECK(sp.apply_aura(victim, 107, attacker.guid()));
    TF_CHECK_EQ(stun_duration(), 4000u);

    // Against a creature there are no diminishing returns.
    Creature& wolf = sw.creature(3.0f);
    for (int i = 0; i < 4; ++i) {
        sp.remove_aura(wolf, 107);
        TF_CHECK(sp.apply_aura(wolf, 107, attacker.guid()));
        TF_CHECK_EQ(wolf.get<spells::AuraState>()->auras.back().duration_ms, 4000u);
    }
}

TF_TEST(spells_dr_control_on_a_player_lasts_8_s_at_most_case_15) {
    SpellsWorld sw;
    auto a = sw.tw.connect();
    Player& victim = sw.mage(a, "Aldara");
    Creature& caster = sw.creature(1.0f);
    sw.spells().apply_aura(victim, 108, caster.guid());  // 15 s root
    TF_CHECK_EQ(victim.get<spells::AuraState>()->auras.at(0).duration_ms, 8000u);
}

TF_TEST(spells_effect_stun_and_silence_stop_casting) {
    SpellsWorld sw;
    auto client = sw.tw.connect();
    Player& mage = sw.mage(client, "Aldara");
    Creature& wolf = sw.creature(3.0f);
    sw.spells().apply_aura(mage, 111, wolf.guid());  // silence
    sw.cast(client, 100, wolf.guid(), 1);
    TF_CHECK_EQ(failure_reason(client), reason(SpellFailReason::SPELL_FAILED_SILENCED));
    sw.spells().remove_aura(mage, 111);

    sw.cast(client, 100, wolf.guid(), 2);
    TF_CHECK(sw.spells().is_casting(mage));
    sw.spells().apply_aura(mage, 107, wolf.guid());  // stun interrupts
    TF_CHECK(!sw.spells().is_casting(mage));
    TF_CHECK(sw.spells().control_flags(mage) & ISpells::control_stunned);
}

TF_TEST(spells_effect_racial_usable_while_stunned_case_21) {
    SpellsWorld sw;
    auto client = sw.tw.connect();
    Player& human = sw.mage(client, "Aldara");
    Creature& wolf = sw.creature(1.0f);
    sw.spells().apply_aura(human, 107, wolf.guid());
    sw.cast(client, 101, wolf.guid(), 1);
    TF_CHECK_EQ(failure_reason(client), reason(SpellFailReason::SPELL_FAILED_CONTROLLED));
    sw.cast(client, 114, ObjectGuid{}, 2);  // Voluntad del superviviente
    TF_CHECK(!sw.spells().has_aura(human, 107));
}

TF_TEST(spells_effect_shield_absorbs_damage) {
    SpellsWorld sw;
    Creature& priest = sw.creature(0.0f);
    priest.faction = Faction::seal;
    Creature& wolf = sw.creature(1.0f);
    sw.spells().apply_aura(priest, 112, priest.guid());  // 50 points
    sw.combat->deal_damage(wolf, priest, 30, DamageSchool::physical, 0);
    TF_CHECK_EQ(sw.stats->of(priest).health, 1000);
    sw.combat->deal_damage(wolf, priest, 30, DamageSchool::physical, 0);
    TF_CHECK_EQ(sw.stats->of(priest).health, 990);
    TF_CHECK(!sw.spells().has_aura(priest, 112));
}

TF_TEST(spells_aura_death_keeps_only_persistent_case_16) {
    SpellsWorld sw;
    auto client = sw.tw.connect();
    Player& p = sw.mage(client, "Aldara");
    sw.spells().apply_aura(p, 104, p.guid());
    sw.spells().apply_aura(p, 115, p.guid());
    sw.tw.world().events().publish(PlayerDied{p.guid(), ObjectGuid{}});
    TF_CHECK(!sw.spells().has_aura(p, 104));
    TF_CHECK(sw.spells().has_aura(p, 115));
}

TF_TEST(spells_aura_cancel_only_own_beneficial_case_18) {
    SpellsWorld sw;
    auto client = sw.tw.connect();
    Player& p = sw.mage(client, "Aldara");
    Creature& wolf = sw.creature(1.0f);
    sw.spells().apply_aura(p, 106, wolf.guid());  // a debuff
    sw.spells().apply_aura(p, 104, p.guid());     // a cancellable buff
    client.send(Opcode::CMSG_CANCEL_AURA, [](ByteBuffer& b) { b.write_u32(106); });
    client.send(Opcode::CMSG_CANCEL_AURA, [](ByteBuffer& b) { b.write_u32(104); });
    sw.tw.tick();
    TF_CHECK(sw.spells().has_aura(p, 106));
    TF_CHECK(!sw.spells().has_aura(p, 104));
}

TF_TEST(spells_aura_dispel_removes_most_recent_magic_case_19) {
    SpellsWorld sw;
    auto a = sw.tw.connect();
    auto b = sw.tw.connect();
    Player& priest = sw.mage(a, "Aldara");
    Player& ally = sw.mage(b, "Bran", 2.0f);
    sw.spells().learn_spell(priest, 113);
    Creature& wolf = sw.creature(3.0f);
    sw.spells().apply_aura(ally, 102, wolf.guid());  // magic debuff, older
    sw.tw.tick();
    sw.spells().apply_aura(ally, 107, wolf.guid());  // no dispel type
    sw.spells().apply_aura(ally, 104, priest.guid());  // magic buff of an ally: never dispelled by an ally
    Creature& wolf2 = sw.creature(3.0f);
    sw.tw.tick();
    sw.spells().apply_aura(ally, 102, wolf2.guid());  // magic debuff, newer
    sw.spells().remove_aura(ally, 107);
    sw.cast(a, 113, ally.guid());
    const auto& auras = ally.get<spells::AuraState>()->auras;
    TF_CHECK_EQ(std::count_if(auras.begin(), auras.end(), [](const spells::Aura& x) { return x.spell->spell_id == 102; }), 1);
    TF_CHECK(std::any_of(auras.begin(), auras.end(), [&](const spells::Aura& x) { return x.caster == wolf.guid(); }));
    TF_CHECK(sw.spells().has_aura(ally, 104));
}

TF_TEST(spells_aura_update_packets_and_events) {
    SpellsWorld sw;
    auto client = sw.tw.connect();
    Player& p = sw.mage(client, "Aldara");
    int applied = 0, removed = 0;
    sw.tw.world().events().subscribe<AuraApplied>([&](const AuraApplied&) { ++applied; });
    sw.tw.world().events().subscribe<AuraRemoved>([&](const AuraRemoved&) { ++removed; });
    sw.spells().apply_aura(p, 104, p.guid());
    sw.spells().remove_aura(p, 104);
    TF_CHECK_EQ(applied, 1);
    TF_CHECK_EQ(removed, 1);
    TF_CHECK_EQ(client.count(Opcode::SMSG_AURA_UPDATE), 2u);
}

// 05 R20: what was cast where fighting was allowed goes on until it ends, like
// WoW, even where nobody can attack any more. Only new attacks are refused.
TF_TEST(spells_aura_periodic_damage_goes_on_where_attacks_are_not_allowed) {
    SpellsWorld sw;
    Creature& caster = sw.creature(0.0f);
    Creature& target = sw.creature(2.0f);
    TF_CHECK(sw.spells().apply_aura(target, 102, caster.guid()));  // 5 every 3 s, 18 s
    sw.tw.advance(milliseconds(3100));
    TF_CHECK_EQ(sw.stats->of(target).health, 995);
    sw.combat->truce = true;
    sw.tw.advance(milliseconds(6000));
    TF_CHECK_EQ(sw.stats->of(target).health, 985);
    sw.tw.advance(milliseconds(12000));
    TF_CHECK_EQ(sw.stats->of(target).health, 970);
    TF_CHECK(!sw.spells().has_aura(target, 102));
}
