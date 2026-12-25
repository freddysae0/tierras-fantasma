#include "game/systems/s05_combat/combat_math.hpp"

#include <algorithm>
#include <cmath>

namespace tf::s05 {

namespace {

template <class T>
bool read(const nlohmann::json& json, const char* key, T& out, std::string& error) {
    if (!json.contains(key)) return true;
    const auto& value = json[key];
    if (!value.is_number()) {
        error = std::string("combat_config: ") + key + " must be a number";
        return false;
    }
    out = value.get<T>();
    return true;
}

}  // namespace

std::optional<CombatTuning> parse_tuning(const nlohmann::json& json, std::string& error) {
    if (!json.is_object()) {
        error = "combat_config: not an object";
        return std::nullopt;
    }
    CombatTuning t;
    const bool ok = read(json, "base_melee_miss_pct", t.base_melee_miss_pct, error) &&
                    read(json, "level_diff_miss_pct", t.level_diff_miss_pct, error) &&
                    read(json, "level_diff_avoid_pct", t.level_diff_avoid_pct, error) &&
                    read(json, "level_diff_crit_pct", t.level_diff_crit_pct, error) &&
                    read(json, "phys_crit_mult", t.phys_crit_mult, error) &&
                    read(json, "armor_k1", t.armor_k1, error) && read(json, "armor_k2", t.armor_k2, error) &&
                    read(json, "armor_cap", t.armor_cap, error) && read(json, "melee_reach", t.melee_reach, error) &&
                    read(json, "ranged_reach", t.ranged_reach, error) &&
                    read(json, "melee_leeway", t.melee_leeway, error) &&
                    read(json, "range_leeway", t.range_leeway, error) &&
                    read(json, "unarmed_damage_min", t.unarmed_damage_min, error) &&
                    read(json, "unarmed_damage_max", t.unarmed_damage_max, error) &&
                    read(json, "unarmed_speed_ms", t.unarmed_speed_ms, error) &&
                    read(json, "ap_per_dps", t.ap_per_dps, error) &&
                    read(json, "main_hand_slot", t.main_hand_slot, error) &&
                    read(json, "off_hand_slot", t.off_hand_slot, error) &&
                    read(json, "ranged_slot", t.ranged_slot, error) &&
                    read(json, "out_of_combat_ms", t.out_of_combat_ms, error) &&
                    read(json, "swing_error_interval_ms", t.swing_error_interval_ms, error) &&
                    read(json, "threat_per_damage", t.threat_per_damage, error) &&
                    read(json, "heal_threat_mult", t.heal_threat_mult, error) &&
                    read(json, "threat_melee_pct", t.threat_melee_pct, error) &&
                    read(json, "threat_ranged_pct", t.threat_ranged_pct, error) &&
                    read(json, "pvp_novice_level", t.pvp_novice_level, error) &&
                    read(json, "max_selections_per_second", t.max_selections_per_second, error);
    if (!ok) return std::nullopt;
    if (t.unarmed_damage_max < t.unarmed_damage_min || t.unarmed_speed_ms == 0 || t.ap_per_dps <= 0.0f) {
        error = "combat_config: unarmed damage or speed out of range";
        return std::nullopt;
    }
    return t;
}

AttackChances attack_chances(const AttackTableInput& in, const CombatTuning& t) {
    const int diff = in.defender_level - in.attacker_level;  // > 0: defender is higher
    const float above = static_cast<float>(std::max(0, diff));
    auto non_negative = [](float v) { return std::max(0.0f, v); };

    AttackChances c;
    c.miss = non_negative(t.base_melee_miss_pct + t.level_diff_miss_pct * above - in.hit_pct);
    c.dodge = non_negative(in.dodge_pct + t.level_diff_avoid_pct * static_cast<float>(diff));
    // Parry and block only from the front, never against ranged attacks.
    const bool frontal_melee = !in.from_behind && !in.ranged;
    c.parry = frontal_melee ? non_negative(in.parry_pct + t.level_diff_avoid_pct * static_cast<float>(diff)) : 0.0f;
    c.block = frontal_melee ? non_negative(in.block_pct) : 0.0f;
    c.crit = non_negative(in.crit_pct - t.level_diff_crit_pct * above);
    return c;
}

HitOutcome roll_attack_table(const AttackChances& c, double roll) {
    double edge = c.miss;
    if (roll < edge) return HitOutcome::miss;
    edge += c.dodge;
    if (roll < edge) return HitOutcome::dodge;
    edge += c.parry;
    if (roll < edge) return HitOutcome::parry;
    edge += c.block;
    if (roll < edge) return HitOutcome::block;
    edge += c.crit;
    if (roll < edge) return HitOutcome::crit;
    return HitOutcome::normal;
}

float armor_reduction(float armor, int attacker_level, const CombatTuning& t) {
    if (armor <= 0.0f) return 0.0f;
    const float reduction = armor / (armor + t.armor_k1 + t.armor_k2 * static_cast<float>(attacker_level));
    return std::min(reduction, t.armor_cap);
}

float resistance_reduction(std::int32_t resistance, int attacker_level, const CombatTuning& t) {
    if (resistance <= 0) return 0.0f;
    const float reduction = 0.75f * static_cast<float>(resistance) / (5.0f * static_cast<float>(std::max(1, attacker_level)));
    return std::min(reduction, t.resistance_cap);
}

double weapon_raw_damage(std::uint32_t min, std::uint32_t max, double roll01, float attack_power,
                         std::uint32_t speed_ms, const CombatTuning& t) {
    const double base = min + roll01 * (static_cast<double>(max) - min);
    return base + attack_power / t.ap_per_dps * (speed_ms / 1000.0);
}

std::uint32_t swing_interval_ms(std::uint32_t speed_ms, float haste_pct) {
    const double interval = speed_ms / (1.0 + std::max(-75.0f, haste_pct) / 100.0);
    return std::max<std::uint32_t>(1, static_cast<std::uint32_t>(std::lround(interval)));
}

PhysicalHit physical_damage(double raw, HitOutcome outcome, float block_value, float armor_fraction, float absorb,
                            const CombatTuning& t) {
    PhysicalHit hit;
    if (outcome == HitOutcome::miss || outcome == HitOutcome::dodge || outcome == HitOutcome::parry) return hit;

    double damage = raw;
    if (outcome == HitOutcome::crit) damage *= t.phys_crit_mult;
    if (outcome == HitOutcome::block) {
        const double blocked = std::min<double>(damage, std::max(0.0f, block_value));
        hit.blocked = static_cast<std::uint32_t>(std::floor(blocked));
        damage -= blocked;
    }
    damage *= 1.0 - armor_fraction;
    const double absorbed = std::min<double>(damage, std::max(0.0f, absorb));
    hit.absorbed = static_cast<std::uint32_t>(std::floor(absorbed));
    damage -= absorbed;

    // One floor at the end; a hit that is not fully blocked or absorbed does at
    // least 1. The epsilon keeps float noise (0.3f is 0.30000001) from losing a point.
    damage += 1e-4;
    const bool fully_stopped = damage <= 1e-3;
    hit.amount = fully_stopped ? 0u : std::max<std::uint32_t>(1, static_cast<std::uint32_t>(std::floor(damage)));
    return hit;
}

}  // namespace tf::s05
