// Content tables of system 03, read once from server/data/s03_stats/ (the
// "world" tables of the spec: player_class_level_stats, player_race_stat_mods,
// power_type_template, stat_conversion, combat_rating_per_level, plus the
// creature base by level and rank). Read-only after load().
#pragma once

#include "game/core/content.hpp"
#include "game/core/contracts/s03_stats.hpp"

#include <array>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace tf::s03 {

enum class MeleeApFormula : std::uint8_t { strength_x2, strength_agility, strength };
enum class RangedApFormula : std::uint8_t { agility_x2, agility, none };
enum class RegenMode : std::uint8_t { tick, continuous };
enum class OnEvent : std::uint8_t { keep, zero, max };  // value on login / resurrect

struct ClassInfo {
    std::uint8_t class_id = 0;
    PowerType power = PowerType::none;
    SecondaryPower secondary = SecondaryPower::none;
    bool can_parry = false, can_block = false;
    MeleeApFormula melee_ap = MeleeApFormula::strength;
    RangedApFormula ranged_ap = RangedApFormula::none;
    float hp_regen_base = 0, hp_regen_spirit_coef = 0, mana_regen_spirit_coef = 0;
    float power_regen_mult = 1.0f;
};

struct LevelStats {
    std::uint32_t base_health = 0, base_mana = 0;
    std::array<std::int32_t, 5> stats{};  // indexed by Stat
};

struct Conversion {
    float agi_per_crit = 0, int_per_spell_crit = 0, agi_per_dodge = 0;  // 0 = not used
};

struct PowerInfo {
    std::uint32_t max_default = 0, max_cap = 0;
    RegenMode mode = RegenMode::tick;
    float regen_per_second = 0, decay_per_tick = 0;
    std::uint32_t decay_delay_ms = 0, spend_pause_ms = 0;
    OnEvent on_login = OnEvent::keep, on_resurrect = OnEvent::keep;
};

struct Constants {
    std::uint32_t regen_tick_ms = 2000;
    float combat_mana_regen_pct = 2.0f, sitting_regen_mult = 1.33f;
    float base_crit_pct = 5, base_spell_crit_pct = 2, base_dodge_pct = 3, base_parry_pct = 5, base_block_pct = 5;
    std::uint32_t unarmed_speed_ms = 2000;
    float rage_per_weapon_second = 2.5f, rage_offhand_factor = 0.5f, rage_taken_factor = 50.0f;
    std::uint32_t rage_taken_max_per_hit = 15;
    float creature_ooc_health_regen_pct = 20.0f;
    std::uint32_t stand_changes_per_second = 4;
    std::uint8_t max_level = 60;
};

struct CreatureLevel {
    std::uint32_t base_health = 0, base_mana = 0, base_armor = 0, attack_power = 0;
};

struct RankMultiplier {
    float health = 1.0f, mana = 1.0f;
};

class StatsData {
public:
    // Parses every file; logs each problem (content.stats_missing for a missing
    // class/level row) and returns false if anything is missing or invalid.
    bool load(ContentStore& content);

    const ClassInfo* class_info(std::uint8_t class_id) const;
    // Levels outside [1, max_level] are clamped. nullptr for an unknown class.
    const LevelStats* level_stats(std::uint8_t class_id, std::uint8_t level) const;
    std::array<std::int32_t, 5> race_mods(std::uint8_t race_id) const;  // zeros for an unknown race
    Conversion conversion(std::uint8_t class_id, std::uint8_t level) const;
    float points_per_percent(CombatRating rating, std::uint8_t level) const;
    const PowerInfo& power(PowerType type) const { return powers_[static_cast<std::size_t>(type)]; }
    const PowerInfo& secondary(SecondaryPower type) const { return secondaries_[static_cast<std::size_t>(type)]; }
    CreatureLevel creature_level(std::uint8_t level) const;
    RankMultiplier rank(std::uint8_t rank) const;
    const Constants& constants() const { return constants_; }

private:
    std::uint8_t clamp_level(std::uint8_t level) const;
    static int key(std::uint8_t class_id, std::uint8_t level) { return class_id * 256 + level; }

    std::map<std::uint8_t, ClassInfo> classes_;
    std::map<int, LevelStats> levels_;
    std::map<std::uint8_t, std::array<std::int32_t, 5>> races_;
    std::map<int, Conversion> conversions_;
    std::array<std::vector<float>, kCombatRatingCount> ratings_;
    std::array<PowerInfo, 5> powers_{};       // indexed by PowerType
    std::array<PowerInfo, 3> secondaries_{};  // indexed by SecondaryPower
    std::vector<CreatureLevel> creature_levels_;  // index = level - 1
    std::map<std::uint8_t, RankMultiplier> ranks_;
    Constants constants_;
};

}  // namespace tf::s03
