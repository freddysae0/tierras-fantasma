// Pure formulas of docs/sistemas/03-atributos-y-recursos.md (no world, no
// state): easy to test and to read next to the spec.
#pragma once

#include "game/systems/s03_stats/stats_data.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace tf::s03 {

// R3: base + 1 per point of the first 20 Stamina + 10 per point above, plus flat
// bonuses; never below 1 (R19).
inline std::uint32_t max_health(std::uint32_t base, std::int32_t stamina, std::int32_t flat) {
    const std::int64_t s = std::max(stamina, 0);
    const std::int64_t value = static_cast<std::int64_t>(base) + std::min<std::int64_t>(s, 20) +
                               10 * std::max<std::int64_t>(s - 20, 0) + flat;
    return static_cast<std::uint32_t>(std::max<std::int64_t>(value, 1));
}

// R4: base + 1 per point of the first 20 Intellect + 15 per point above.
inline std::uint32_t max_mana(std::uint32_t base, std::int32_t intellect, std::int32_t flat) {
    const std::int64_t i = std::max(intellect, 0);
    const std::int64_t value = static_cast<std::int64_t>(base) + std::min<std::int64_t>(i, 20) +
                               15 * std::max<std::int64_t>(i - 20, 0) + flat;
    return static_cast<std::uint32_t>(std::max<std::int64_t>(value, 0));
}

// Table "Valores derivados": melee attack power, minimum 0.
inline std::uint32_t melee_attack_power(MeleeApFormula formula, std::int32_t strength, std::int32_t agility, int level) {
    std::int64_t ap = 0;
    switch (formula) {
        case MeleeApFormula::strength_x2: ap = 2LL * strength + 2LL * level - 20; break;
        case MeleeApFormula::strength_agility: ap = static_cast<std::int64_t>(strength) + agility + 2LL * level - 20; break;
        case MeleeApFormula::strength: ap = static_cast<std::int64_t>(strength) - 10; break;
    }
    return static_cast<std::uint32_t>(std::max<std::int64_t>(ap, 0));
}

inline std::uint32_t ranged_attack_power(RangedApFormula formula, std::int32_t agility, int level) {
    std::int64_t ap = 0;
    switch (formula) {
        case RangedApFormula::agility_x2: ap = 2LL * agility + 2LL * level - 10; break;
        case RangedApFormula::agility: ap = static_cast<std::int64_t>(agility) - 10; break;
        case RangedApFormula::none: ap = 0; break;
    }
    return static_cast<std::uint32_t>(std::max<std::int64_t>(ap, 0));
}

// R7: percentage = points / points_per_1%.
inline float rating_percent(std::int32_t points, float points_per_percent) {
    return points_per_percent > 0.0f ? static_cast<float>(points) / points_per_percent : 0.0f;
}

// "attribute / attribute_per_1%" with 0 meaning "this class does not use it".
inline float stat_percent(std::int32_t value, float per_percent) {
    return per_percent > 0.0f ? static_cast<float>(std::max(value, 0)) / per_percent : 0.0f;
}

// R11: rage for an auto attack hit: round(2.5 x speed_s x hand factor), x2 on crit.
inline std::int32_t rage_from_hit(std::uint32_t weapon_speed_ms, bool off_hand, bool critical, const Constants& c) {
    const double factor = off_hand ? c.rage_offhand_factor : 1.0;
    const double rage = c.rage_per_weapon_second * (weapon_speed_ms / 1000.0) * factor * (critical ? 2.0 : 1.0);
    return static_cast<std::int32_t>(std::lround(rage));
}

// R11: rage for damage taken: ceil(50 x damage / max_health), at most 15.
inline std::int32_t rage_from_damage_taken(std::uint32_t damage, std::uint32_t max_health, const Constants& c) {
    if (damage == 0 || max_health == 0) return 0;
    const double rage = std::ceil(c.rage_taken_factor * damage / max_health - 1e-9);
    return static_cast<std::int32_t>(std::min<double>(rage, c.rage_taken_max_per_hit));
}

// R9: health regained every tick out of combat (before the sitting bonus).
inline double health_regen_per_tick(const ClassInfo& c, std::int32_t spirit) {
    return c.hp_regen_base + std::max(spirit, 0) * c.hp_regen_spirit_coef;
}

// R10: the Spirit part of mana regeneration (only 5 s after the last spend).
inline double mana_spirit_regen_per_tick(const ClassInfo& c, std::int32_t spirit, std::int32_t intellect) {
    return std::max(spirit, 0) * c.mana_regen_spirit_coef + std::sqrt(static_cast<double>(std::max(intellect, 0)));
}

// R10: the part that never stops: combat_pct of base mana, plus gear mana per 5 s.
inline double mana_base_regen_per_tick(std::uint32_t base_mana, std::uint32_t mana_per_5, const Constants& c) {
    return base_mana * c.combat_mana_regen_pct / 100.0 + mana_per_5 * (c.regen_tick_ms / 5000.0);
}

}  // namespace tf::s03
