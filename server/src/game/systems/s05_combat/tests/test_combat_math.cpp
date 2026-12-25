// The formulas of docs/sistemas/05-combate.md, with the numbers of its
// "Casos de prueba" section.
#include "game/systems/s05_combat/combat_math.hpp"
#include "tests/tf_test.hpp"

#include <cmath>
#include <random>

using namespace tf::s05;

namespace {

bool near(double a, double b, double tolerance) { return std::fabs(a - b) <= tolerance; }

}  // namespace

TF_TEST(combat_math_attack_table_level_difference) {
    CombatTuning t;
    AttackTableInput in{.attacker_level = 10, .defender_level = 12, .hit_pct = 0, .crit_pct = 10,
                        .dodge_pct = 5, .parry_pct = 5, .block_pct = 0};
    auto c = attack_chances(in, t);
    TF_CHECK(near(c.miss, 7.0, 1e-4));
    TF_CHECK(near(c.dodge, 6.0, 1e-4));
    TF_CHECK(near(c.parry, 6.0, 1e-4));
    TF_CHECK(near(c.crit, 8.0, 1e-4));

    in.hit_pct = 9;  // miss never below 0
    TF_CHECK(near(attack_chances(in, t).miss, 0.0, 1e-6));
}

TF_TEST(combat_math_attack_table_order_one_roll) {
    AttackChances c{.miss = 5, .dodge = 5, .parry = 5, .block = 5, .crit = 10};
    TF_CHECK(roll_attack_table(c, 0.0) == HitOutcome::miss);
    TF_CHECK(roll_attack_table(c, 4.99) == HitOutcome::miss);
    TF_CHECK(roll_attack_table(c, 5.0) == HitOutcome::dodge);
    TF_CHECK(roll_attack_table(c, 10.0) == HitOutcome::parry);
    TF_CHECK(roll_attack_table(c, 15.0) == HitOutcome::block);
    TF_CHECK(roll_attack_table(c, 20.0) == HitOutcome::crit);
    TF_CHECK(roll_attack_table(c, 29.99) == HitOutcome::crit);
    TF_CHECK(roll_attack_table(c, 30.0) == HitOutcome::normal);
    TF_CHECK(roll_attack_table(c, 99.99) == HitOutcome::normal);
}

// Case 5: 100,000 swings with a fixed seed land within +-0.5 % of the table.
TF_TEST(combat_math_attack_table_distribution_fixed_seed) {
    CombatTuning t;
    AttackTableInput in{.attacker_level = 10, .defender_level = 12, .crit_pct = 12, .dodge_pct = 5, .parry_pct = 5};
    const auto c = attack_chances(in, t);
    std::mt19937_64 rng(1234);
    std::uniform_real_distribution<double> roll(0.0, 100.0);
    int counts[6] = {};
    const int n = 100000;
    for (int i = 0; i < n; ++i) ++counts[static_cast<int>(roll_attack_table(c, roll(rng)))];
    auto pct = [&](HitOutcome o) { return 100.0 * counts[static_cast<int>(o)] / n; };
    TF_CHECK(near(pct(HitOutcome::miss), 7.0, 0.5));
    TF_CHECK(near(pct(HitOutcome::dodge), 6.0, 0.5));
    TF_CHECK(near(pct(HitOutcome::parry), 6.0, 0.5));
    TF_CHECK(near(pct(HitOutcome::crit), 10.0, 0.5));
}

// Cases 6 and 7: from behind or at range, never parry nor block.
TF_TEST(combat_math_attack_table_behind_and_ranged) {
    CombatTuning t;
    AttackTableInput in{.parry_pct = 20, .block_pct = 20, .from_behind = true};
    auto behind = attack_chances(in, t);
    TF_CHECK(behind.parry == 0.0f && behind.block == 0.0f);
    in.from_behind = false;
    in.ranged = true;
    auto ranged = attack_chances(in, t);
    TF_CHECK(ranged.parry == 0.0f && ranged.block == 0.0f);
    in.ranged = false;
    auto front = attack_chances(in, t);
    TF_CHECK(front.parry == 20.0f && front.block == 20.0f);
}

// Case 9: 1000 armor against level 20 = 32.3 %; huge armor capped at 75 %.
TF_TEST(combat_math_armor_formula_and_cap) {
    CombatTuning t;
    TF_CHECK(near(armor_reduction(1000, 20, t), 1000.0 / 3100.0, 1e-5));
    TF_CHECK(near(armor_reduction(1'000'000, 20, t), 0.75, 1e-6));
    TF_CHECK(armor_reduction(0, 20, t) == 0.0f);
}

// Case 10: against level 10, 50 of resistance stops 75 % and 20 stops 30 %.
TF_TEST(combat_math_resistance_formula_and_cap) {
    CombatTuning t;
    TF_CHECK(near(resistance_reduction(50, 10, t), 0.75, 1e-6));
    TF_CHECK(near(resistance_reduction(500, 10, t), 0.75, 1e-6));
    TF_CHECK(near(resistance_reduction(20, 10, t), 0.30, 1e-6));
    TF_CHECK(resistance_reduction(0, 10, t) == 0.0f);
    TF_CHECK(resistance_reduction(-20, 10, t) == 0.0f);
}

// Case 11: 100, crit, 30 % armor and a 50 absorb shield: 200 -> 140 -> 90.
TF_TEST(combat_math_damage_order) {
    CombatTuning t;
    auto hit = physical_damage(100, HitOutcome::crit, 0, 0.30f, 50, t);
    TF_CHECK_EQ(hit.amount, 90u);
    TF_CHECK_EQ(hit.absorbed, 50u);

    // Block comes before armor: (100 - 30) * 0.5 = 35.
    auto blocked = physical_damage(100, HitOutcome::block, 30, 0.5f, 0, t);
    TF_CHECK_EQ(blocked.amount, 35u);
    TF_CHECK_EQ(blocked.blocked, 30u);

    // Minimum 1 if it hits; 0 for miss, dodge and parry; floored once.
    TF_CHECK_EQ(physical_damage(0.4, HitOutcome::normal, 0, 0.75f, 0, t).amount, 1u);
    TF_CHECK_EQ(physical_damage(100, HitOutcome::dodge, 0, 0, 0, t).amount, 0u);
    TF_CHECK_EQ(physical_damage(100, HitOutcome::parry, 0, 0, 0, t).amount, 0u);
    TF_CHECK_EQ(physical_damage(10.9, HitOutcome::normal, 0, 0, 0, t).amount, 10u);
    // A block bigger than the hit stops it whole.
    TF_CHECK_EQ(physical_damage(10, HitOutcome::block, 50, 0, 0, t).amount, 0u);
}

TF_TEST(combat_math_weapon_damage_and_speed) {
    CombatTuning t;
    // 10-20 at 2.8 s with 140 AP: 10 + 0.5 * 10 + 140 / 14 * 2.8 = 43.
    TF_CHECK(near(weapon_raw_damage(10, 20, 0.5, 140, 2800, t), 43.0, 1e-9));
    TF_CHECK_EQ(swing_interval_ms(2000, 0), 2000u);
    TF_CHECK_EQ(swing_interval_ms(2000, 25), 1600u);
    TF_CHECK_EQ(swing_interval_ms(2000, -20), 2500u);
}

TF_TEST(combat_math_parse_tuning) {
    std::string error;
    auto ok = parse_tuning(nlohmann::json{{"melee_reach", 1.5}, {"out_of_combat_ms", 3000}}, error);
    TF_CHECK(ok.has_value());
    if (ok) {
        TF_CHECK(ok->melee_reach == 1.5f);
        TF_CHECK_EQ(ok->out_of_combat_ms, 3000u);
        TF_CHECK(ok->armor_k1 == 400.0f);  // default kept
    }
    TF_CHECK(!parse_tuning(nlohmann::json{{"melee_reach", "far"}}, error).has_value());
}
