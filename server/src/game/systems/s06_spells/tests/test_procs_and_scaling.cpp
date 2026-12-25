// What the talents and spells up to level 60 need from the engine: procs,
// cheating death, power from gear, haste, and damage auras applied once.
#include "game/systems/s06_spells/tests/spells_fixture.hpp"

using namespace tf;
using namespace tf::test;
using namespace tf::test::s06;
using std::chrono::milliseconds;

TF_TEST(spells_damage_auras_count_once) {
    SpellsWorld sw;
    Creature& caster = sw.creature(0.0f);
    Creature& target = sw.creature(2.0f);
    sw.spells().apply_aura(caster, 130, caster.guid());  // +50 %
    TF_CHECK(sw.spells().cast(caster, 122, target.guid()));  // 10 points
    TF_CHECK_EQ(sw.stats->of(target).health, 985);
}

TF_TEST(spells_proc_on_hit_filters_the_spell_and_waits_its_cooldown) {
    SpellsWorld sw;
    Creature& caster = sw.creature(0.0f);
    Creature& target = sw.creature(2.0f);
    sw.stats->of(caster).health = 500;
    sw.spells().apply_aura(caster, 131, caster.guid());
    sw.spells().cast(caster, 121, target.guid());  // another spell: nothing
    TF_CHECK_EQ(sw.stats->of(caster).health, 500);
    sw.tw.advance(milliseconds(1600));
    sw.spells().cast(caster, 122, target.guid());
    TF_CHECK_EQ(sw.stats->of(caster).health, 520);
    sw.tw.advance(milliseconds(1600));
    sw.spells().cast(caster, 122, target.guid());  // 1.6 s later: still waiting
    TF_CHECK_EQ(sw.stats->of(caster).health, 520);
    sw.tw.advance(milliseconds(1600));
    sw.spells().cast(caster, 122, target.guid());
    TF_CHECK_EQ(sw.stats->of(caster).health, 540);
}

TF_TEST(spells_proc_charge_is_spent_by_the_hit_it_improved) {
    SpellsWorld sw;
    Creature& caster = sw.creature(0.0f);
    Creature& target = sw.creature(2.0f);
    sw.spells().apply_aura(caster, 133, caster.guid());  // the next hit does double
    sw.spells().cast(caster, 122, target.guid());
    TF_CHECK_EQ(sw.stats->of(target).health, 980);
    TF_CHECK(!sw.spells().has_aura(caster, 133));
    sw.tw.advance(milliseconds(1600));
    sw.spells().cast(caster, 122, target.guid());
    TF_CHECK_EQ(sw.stats->of(target).health, 970);
}

TF_TEST(spells_proc_on_hit_taken_answers_the_attacker_without_looping) {
    SpellsWorld sw;
    Creature& a = sw.creature(0.0f);
    Creature& b = sw.creature(2.0f);
    sw.spells().apply_aura(a, 134, a.guid());
    sw.spells().apply_aura(b, 134, b.guid());  // both answer: it must stop
    sw.combat->deal_damage(b, a, 10, DamageSchool::physical, 0);
    TF_CHECK_EQ(sw.stats->of(a).health, 990);
    TF_CHECK_EQ(sw.stats->of(b).health, 993);
}

TF_TEST(spells_proc_on_kill) {
    SpellsWorld sw;
    Creature& killer = sw.creature(0.0f);
    Creature& prey = sw.creature(2.0f);
    sw.stats->of(killer).health = 500;
    sw.spells().apply_aura(killer, 136, killer.guid());
    sw.tw.world().events().publish(CreatureKilled{prey.guid(), 1, 1, killer.guid(), killer.guid()});
    TF_CHECK_EQ(sw.stats->of(killer).health, 520);
}

TF_TEST(spells_cheat_death_saves_once) {
    SpellsWorld sw;
    Creature& enemy = sw.creature(0.0f);
    Creature& monk = sw.creature(2.0f);
    sw.stats->of(monk).health = 50;
    sw.spells().apply_aura(monk, 137, monk.guid());
    sw.combat->deal_damage(enemy, monk, 20, DamageSchool::physical, 0);
    TF_CHECK_EQ(sw.stats->of(monk).health, 30);
    TF_CHECK(sw.spells().has_aura(monk, 137));  // it was not a deadly hit
    sw.combat->deal_damage(enemy, monk, 5000, DamageSchool::physical, 0);
    TF_CHECK_EQ(sw.stats->of(monk).health, 301);  // 1 point, and 30 % of 1000
    TF_CHECK(!sw.spells().has_aura(monk, 137));
    sw.combat->deal_damage(enemy, monk, 5000, DamageSchool::physical, 0);
    TF_CHECK_EQ(sw.stats->of(monk).health, 0);
}

TF_TEST(spells_grow_with_the_spell_power_and_attack_power_of_the_gear) {
    SpellsWorld sw;
    Creature& caster = sw.creature(0.0f);
    Creature& target = sw.creature(2.0f);
    sw.stats->of(caster).derived.spell_power = 40;    // x 0.5
    sw.stats->of(caster).derived.attack_power = 200;  // x 0.1
    sw.spells().cast(caster, 139, target.guid());
    TF_CHECK_EQ(sw.stats->of(target).health, 1000 - 10 - 20 - 20);
}

TF_TEST(spells_haste_shortens_the_cast) {
    SpellsWorld sw;
    Creature& caster = sw.creature(0.0f);
    Creature& target = sw.creature(2.0f);
    sw.stats->of(caster).derived.haste = 25.0f;  // 2000 / 1.25 = 1600
    sw.spells().cast(caster, 140, target.guid());
    sw.tw.advance(milliseconds(1500));
    TF_CHECK_EQ(sw.stats->of(target).health, 1000);
    sw.tw.advance(milliseconds(200));
    TF_CHECK_EQ(sw.stats->of(target).health, 990);
}

TF_TEST(spells_flat_health_and_power_auras_reach_the_stats) {
    SpellsWorld sw;
    Creature& unit = sw.creature(0.0f);
    sw.spells().apply_aura(unit, 141, unit.guid());
    const auto& sp = sw.spells();
    TF_CHECK_EQ(sp.aura_stat_modifier(unit, stat_mod::max_health), 100);
    TF_CHECK_EQ(sp.aura_stat_modifier(unit, stat_mod::attack_power), 40);
    TF_CHECK_EQ(sp.aura_stat_modifier(unit, stat_mod::ranged_attack_power), 40);
    TF_CHECK_EQ(sp.aura_stat_modifier(unit, stat_mod::spell_power), 30);
    TF_CHECK(sw.stats->of(unit).recalculations >= 1u);
}

TF_TEST(spells_proc_on_swing_ignores_spells) {
    SpellsWorld sw;
    Creature& caster = sw.creature(0.0f);
    Creature& target = sw.creature(2.0f);
    sw.stats->of(caster).health = 500;
    sw.spells().apply_aura(caster, 142, caster.guid());
    sw.spells().cast(caster, 122, target.guid());
    TF_CHECK_EQ(sw.stats->of(caster).health, 500);
    sw.combat->deal_damage(caster, target, 10, DamageSchool::physical, 0);  // an automatic attack
    TF_CHECK_EQ(sw.stats->of(caster).health, 520);
}

TF_TEST(spells_proc_on_cast_helps_the_next_one_and_not_the_one_that_gave_it) {
    SpellsWorld sw;
    Creature& caster = sw.creature(0.0f);
    Creature& target = sw.creature(2.0f);
    sw.spells().apply_aura(caster, 143, caster.guid());
    sw.spells().cast(caster, 122, target.guid());
    TF_CHECK_EQ(sw.stats->of(target).health, 990);
    TF_CHECK(sw.spells().has_aura(caster, 133));
    sw.tw.advance(milliseconds(1600));
    sw.spells().cast(caster, 121, target.guid());
    TF_CHECK(!sw.spells().has_aura(caster, 133));  // spent by the next hit
}

TF_TEST(spells_healing_auras_also_help_heals_over_time) {
    SpellsWorld sw;
    Creature& healer = sw.creature(0.0f);
    sw.stats->of(healer).health = 500;
    sw.spells().apply_aura(healer, 145, healer.guid());
    sw.spells().apply_aura(healer, 144, healer.guid());
    sw.tw.advance(milliseconds(1100));
    TF_CHECK_EQ(sw.stats->of(healer).health, 515);
}
