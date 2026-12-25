// The numbers of docs/sistemas/04-experiencia-y-niveles.md, loaded from
// server/data/s04_experience/*.json (R19), and the pure formulas that use them.
// No World, no Player: everything here is easy to test with plain values.
//
//   player_xp_for_level.json  curve: XP to go from level n to n+1 (R1)
//   xp_level_rules.json       gray level and ZD ("zero difference") per level
//   xp_source_config.json     multipliers per rank, colour, source and rest
#pragma once

#include "game/core/content.hpp"

#include <array>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace tf::s04 {

// Colour of a gathering node or recipe for the player's skill (13).
enum class DifficultyColor : std::uint8_t { gray = 0, green = 1, yellow = 2, orange = 3, unknown = 0xFF };

struct XpRules {
    std::uint8_t max_level = 60;
    std::vector<std::uint32_t> xp_to_next;  // index = level (0 unused)
    std::vector<std::uint8_t> gray;         // index = level
    std::vector<std::uint8_t> zero_difference;

    std::vector<double> rank_mult;  // CreatureInfo::rank -> multiplier
    double explore_mult = 3.0;
    double explore_gray_mult = 0.1;
    double gather_mult = 0.4;
    std::vector<double> group_mult;    // by members, from 1
    float group_range_tiles = 40.0f;   // from the corpse
    double craft_mult = 0.6;
    std::array<double, 4> color_mult{0.0, 0.5, 0.75, 1.0};
    double rest_rate_inn = 0.05;       // of the level's XP per rest period
    double rest_period_hours = 8.0;
    double rest_rate_outside_mult = 0.25;
    double rest_cap_mult = 1.5;
    std::map<std::uint8_t, std::uint32_t> race_xp_bonus_pct;

    // Loads and checks the three files. nullopt + content.errors() on any problem,
    // including a missing curve row between 1 and max_level - 1 (R1).
    static std::optional<XpRules> load(ContentStore& content, std::uint8_t max_level);

    // MXP(x) = 45 + 5x: XP of a creature of your own level.
    static std::uint32_t mxp(std::uint8_t level) { return 45u + 5u * level; }

    std::uint32_t xp_for_next_level(std::uint8_t level) const;  // 0 at max level
    std::uint8_t gray_level(std::uint8_t player_level) const;
    std::uint8_t zd(std::uint8_t player_level) const;
    std::uint32_t race_bonus_pct(std::uint8_t race_id) const;

    // Solo XP of a creature before rank and template modifier.
    std::uint32_t creature_base_xp(std::uint8_t player_level, std::uint8_t creature_level) const;
    // With rank multiplier and experience_modifier (floor at the end).
    std::uint32_t creature_kill_xp(std::uint8_t player_level, std::uint8_t creature_level, std::uint8_t rank,
                                   float experience_modifier) const;
    // What a member of a group gets of a creature worth `creature_xp` (R17): the
    // bonus for the size of the group, split by level. `bonus` is part of `xp`.
    struct Share {
        std::uint32_t xp = 0, bonus = 0;
    };
    Share group_share(std::uint32_t creature_xp, std::size_t members, std::uint8_t level, std::uint32_t level_sum) const;
    std::uint32_t exploration_xp(std::uint8_t player_level, std::uint8_t region_level) const;
    std::uint32_t gathering_xp(std::uint8_t resource_level, DifficultyColor color) const;
    std::uint32_t crafting_xp(std::uint8_t recipe_level, DifficultyColor color) const;

    // Rested reserve cap for a level (1.5 levels; 0 at max level).
    double rest_cap(std::uint8_t level) const;
    // Rest gained in `seconds` at `level`: in a rest area (online or offline) the
    // full rate; offline outside, `rest_rate_outside_mult` of it.
    double rest_gain(std::uint8_t level, std::uint64_t seconds, bool in_rest_area) const;
};

}  // namespace tf::s04
