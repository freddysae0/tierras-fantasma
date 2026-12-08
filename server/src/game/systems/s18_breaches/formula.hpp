// The battle formula (docs/sistemas/18-brechas-y-jcj.md, "Fórmula de la
// batalla"). A pure function: snapshot in, results out. No floats, no clock,
// no world: the same snapshot, formula version and seeds always give the same
// result, bit for bit, on any machine (R16). That is what lets us replay a
// stored battle (R25) and run it on the DB worker thread (R15).
//
// Units: "contribution" values are integers scaled by 1000 (milli-units);
// every percentage is in thousandths (100 = +10 %).
#pragma once

#include "game/core/entity.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace tf::breaches {

enum class Side : std::uint8_t { attack = 0, defense = 1 };
enum class DruidMode : std::uint8_t { none = 0, attack = 1, defense = 2 };

enum class EffectKind : std::uint8_t {
    attack_pct,              // own contribution when attacking
    defense_pct,             // own contribution when defending
    enemy_defense_pct,       // rogue: lowers the enemy defenders before adding (side sum, capped)
    flat_defense,            // shaman totems: flat contribution when defending
    casualty_reduction,      // class: whole side (capped); race: only oneself
    xp_bonus,                // priest: more XP for the whole side (capped)
    attack_per_5_defenders,  // mage: per 5 defenders, capped
    multi_cycle_debuff,      // warlock: weakens the Brecha for duration_cycles battles
    never_falls,             // monk
};

struct ClassEffect {
    std::uint8_t class_id = 0;
    EffectKind kind = EffectKind::attack_pct;
    DruidMode mode = DruidMode::none;  // none = whatever the mode
    std::int64_t value_milli = 0;
    std::uint32_t duration_cycles = 0;
};

struct RaceEffect {
    std::uint8_t race_id = 0;
    EffectKind kind = EffectKind::attack_pct;  // attack_pct, defense_pct or casualty_reduction
    std::int64_t value_milli = 0;
};

struct FormulaConstants {
    std::int64_t power_per_level = 0;
    std::int64_t power_per_item_level = 0;
    std::int64_t k_dr_milli = 0;  // diminishing returns: contribution = p / (1 + p * k_dr)
    std::int64_t supply_cap_milli = 0;
    std::int64_t roll_range_milli = 0;
    std::int64_t grace_fortification_milli = 0;
    std::int64_t casualty_base_milli = 0;
    std::int64_t casualty_reduction_cap_milli = 0;
    std::int64_t enemy_defense_cap_milli = 0;
    std::int64_t debuff_cap_milli = 0;
    std::int64_t mage_bonus_cap_milli = 0;
    std::int64_t xp_bonus_cap_milli = 0;
    std::int64_t xp_win_milli = 0;   // 04: 0.08 of the level's XP
    std::int64_t xp_loss_milli = 0;  // 0.05
    std::int64_t honor_participation = 0;
    std::int64_t honor_win_milli = 0;
    std::int64_t honor_flip_milli = 0;
};

struct Formula {
    std::uint16_t version = 0;
    FormulaConstants constants;
    std::vector<ClassEffect> class_effects;
    std::vector<RaceEffect> race_effects;
};

// --- inputs: the snapshot taken at lock time (R14) ---

struct ParticipantInput {
    std::uint64_t guid = 0;
    std::uint32_t brecha_id = 0;
    Side side = Side::defense;
    DruidMode mode = DruidMode::none;
    std::uint8_t level = 1;
    std::uint8_t class_id = 0;
    std::uint8_t race_id = 0;
    std::int64_t power = 0;
    std::int64_t supply_bonus_milli = 0;
    bool eligible = true;  // R30: false = counts in the battle, gets no rewards
};

struct BrechaInput {
    std::uint32_t brecha_id = 0;
    Faction owner = Faction::none;
    std::uint16_t category_id = 0;
    std::int64_t fortification = 0;  // contribution units, grace already applied
    std::int64_t debuff_milli = 0;   // active warlock debuff (0 = none)
    std::uint64_t seed = 0;
    std::uint32_t loot_table_win = 0;
    std::uint32_t loot_table_loss = 0;
};

struct BattleInput {
    std::uint32_t battle_id = 0;
    std::vector<BrechaInput> brechas;
    std::vector<ParticipantInput> participants;
};

// --- outputs ---

struct BrechaOutcome {
    std::uint32_t brecha_id = 0;
    std::uint32_t attackers = 0;
    std::uint32_t defenders = 0;
    std::int64_t attack_raw = 0;
    std::int64_t defense_raw = 0;
    std::int32_t roll_attack = 0;
    std::int32_t roll_defense = 0;
    std::int64_t attack_final = 0;
    std::int64_t defense_final = 0;
    Faction old_owner = Faction::none;
    Faction new_owner = Faction::none;
    bool flipped = false;
    std::int64_t debuff_set_milli = 0;  // > 0: warlocks weakened it for debuff_cycles
    std::uint32_t debuff_cycles = 0;

    bool operator==(const BrechaOutcome&) const = default;
};

struct ParticipantOutcome {
    std::uint64_t guid = 0;
    std::uint32_t brecha_id = 0;
    Side side = Side::defense;
    bool contested = false;  // the Brecha had attackers
    bool won = false;
    bool fallen = false;
    bool eligible = true;
    std::int64_t xp_milli = 0;  // fraction of xp_for_next_level(level), in thousandths
    std::uint32_t honor = 0;
    std::uint32_t loot_table = 0;
    std::uint64_t loot_seed = 0;
    bool consume_supplies = false;
    std::uint8_t level = 1;

    bool operator==(const ParticipantOutcome&) const = default;
};

struct BattleOutput {
    std::vector<BrechaOutcome> brechas;
    std::vector<ParticipantOutcome> participants;

    bool operator==(const BattleOutput&) const = default;
};

// Power read from the server at snapshot time: base by level plus gear.
std::int64_t participant_power(const FormulaConstants& c, std::uint8_t level, std::int64_t average_item_level);

// Contribution with diminishing returns, in milli-units.
std::int64_t contribution(const FormulaConstants& c, std::int64_t power);

BattleOutput resolve_battle(const BattleInput& input, const Formula& formula);

}  // namespace tf::breaches
