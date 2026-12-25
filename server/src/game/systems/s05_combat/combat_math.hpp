// The pure formulas of combat (docs/sistemas/05-combate.md, decisions 9-17),
// without World, entities or randomness: every function takes the dice roll
// as an argument, so tests can check each rule with exact numbers.
#pragma once

#include <nlohmann/json.hpp>

#include <cstdint>
#include <optional>
#include <string>

namespace tf::s05 {

// The constants of combat_config (server/data/s05_combat/combat_config.json).
// Percentages are in points (5 = 5 %), distances in tiles, times in ms.
struct CombatTuning {
    float base_melee_miss_pct = 5.0f;
    float level_diff_miss_pct = 1.0f;   // per level the defender is above
    float level_diff_avoid_pct = 0.5f;  // dodge and parry, per level of difference
    float level_diff_crit_pct = 1.0f;   // crit lost per level the defender is above
    float phys_crit_mult = 2.0f;
    float armor_k1 = 400.0f;
    float armor_k2 = 85.0f;
    float armor_cap = 0.75f;
    float resistance_cap = 0.75f;
    float melee_reach = 0.8f;
    float ranged_reach = 10.0f;
    float melee_leeway = 0.5f;
    float range_leeway = 1.0f;
    std::uint32_t unarmed_damage_min = 1;
    std::uint32_t unarmed_damage_max = 2;
    std::uint32_t unarmed_speed_ms = 2000;
    float ap_per_dps = 14.0f;
    std::uint8_t main_hand_slot = 14;
    std::uint8_t off_hand_slot = 15;
    std::uint8_t ranged_slot = 16;
    std::uint32_t out_of_combat_ms = 5000;
    std::uint32_t swing_error_interval_ms = 1000;
    float threat_per_damage = 1.0f;
    float heal_threat_mult = 0.5f;
    float threat_melee_pct = 110.0f;
    float threat_ranged_pct = 130.0f;
    std::uint8_t pvp_novice_level = 10;
    std::uint32_t max_selections_per_second = 4;
};

// Missing keys keep their default; a key with the wrong type is an error.
std::optional<CombatTuning> parse_tuning(const nlohmann::json& json, std::string& error);

// One roll, first match wins (decision 13). Not the protocol's AttackHitResult:
// that one is the wire format and is converted in combat.cpp.
enum class HitOutcome : std::uint8_t { miss, dodge, parry, block, crit, normal };

struct AttackTableInput {
    int attacker_level = 1;
    int defender_level = 1;
    float hit_pct = 0.0f;    // attacker
    float crit_pct = 5.0f;   // attacker
    float dodge_pct = 5.0f;  // defender
    float parry_pct = 5.0f;  // defender (0 if it cannot parry)
    float block_pct = 0.0f;  // defender (0 without a shield)
    bool from_behind = false;
    bool ranged = false;
};

// Width of each slice of the table, in percent, never negative.
struct AttackChances {
    float miss = 0, dodge = 0, parry = 0, block = 0, crit = 0;
};

AttackChances attack_chances(const AttackTableInput& input, const CombatTuning& tuning);
// roll in [0, 100).
HitOutcome roll_attack_table(const AttackChances& chances, double roll);

// Armor reduction in [0, armor_cap] (decision 15).
float armor_reduction(float armor, int attacker_level, const CombatTuning& tuning);

// Damage of a magic school that a resistance stops, in [0, resistance_cap] (decision 16).
float resistance_reduction(std::int32_t resistance, int attacker_level, const CombatTuning& tuning);

// Raw weapon damage (decision 10): min + roll01 * (max - min) + AP / 14 * speed in s.
double weapon_raw_damage(std::uint32_t min, std::uint32_t max, double roll01, float attack_power,
                         std::uint32_t speed_ms, const CombatTuning& tuning);

// Milliseconds between swings: speed / (1 + haste). Negative haste (a curse) makes it slower.
std::uint32_t swing_interval_ms(std::uint32_t speed_ms, float haste_pct);

struct PhysicalHit {
    std::uint32_t amount = 0;   // after everything, floored once
    std::uint32_t blocked = 0;  // removed by the block
    std::uint32_t absorbed = 0;
};

// Decision 17: raw -> crit -> block -> armor -> absorb -> floor once,
// minimum 1 if it hit and was not absorbed whole. Miss, dodge and parry = 0.
PhysicalHit physical_damage(double raw, HitOutcome outcome, float block_value, float armor_reduction_fraction,
                            float absorb, const CombatTuning& tuning);

}  // namespace tf::s05
