#include "game/systems/s04_experience/xp_rules.hpp"

#include "game/core/content_schema.hpp"

#include <algorithm>
#include <cmath>

namespace tf::s04 {

namespace {

// Floor that forgives the binary error of doubles (110 * 1.15 = 126.4999...).
std::uint32_t floor_xp(double value) {
    if (value <= 0.0) return 0;
    return static_cast<std::uint32_t>(std::floor(value + 1e-6));
}

bool read_levels(ContentStore& content, const std::string& file, const std::vector<FieldRule>& rules, nlohmann::json& out) {
    auto json = content.load(file);
    if (!json) return false;
    if (!json->is_object() || !json->contains("levels")) {
        content.add_error(file + ": missing \"levels\"");
        return false;
    }
    auto errors = validate_records((*json)["levels"], rules, file, "level");
    for (auto& e : errors) content.add_error(std::move(e));
    if (!errors.empty()) return false;
    out = (*json)["levels"];
    return true;
}

}  // namespace

std::optional<XpRules> XpRules::load(ContentStore& content, std::uint8_t max_level) {
    XpRules rules;
    rules.max_level = max_level;
    if (max_level < 2) {
        content.add_error("s04_experience: Experience.MaxPlayerLevel must be at least 2");
        return std::nullopt;
    }

    nlohmann::json curve;
    if (!read_levels(content, "s04_experience/player_xp_for_level.json",
                     {{"level", FieldType::unsigned_integer}, {"xp_to_next", FieldType::unsigned_integer}}, curve)) {
        return std::nullopt;
    }
    rules.xp_to_next.assign(max_level + 1u, 0);
    for (const auto& row : curve) {
        const auto level = row["level"].get<std::uint32_t>();
        if (level >= 1 && level < max_level) rules.xp_to_next[level] = row["xp_to_next"].get<std::uint32_t>();
    }
    bool ok = true;
    for (std::uint32_t level = 1; level < max_level; ++level) {
        if (rules.xp_to_next[level] == 0) {
            content.add_error("s04_experience/player_xp_for_level.json: no row for level " + std::to_string(level));
            ok = false;
        }
    }

    nlohmann::json level_rules;
    if (!read_levels(content, "s04_experience/xp_level_rules.json",
                     {{"level", FieldType::unsigned_integer},
                      {"gray_level", FieldType::unsigned_integer},
                      {"zero_difference", FieldType::unsigned_integer}},
                     level_rules)) {
        return std::nullopt;
    }
    rules.gray.assign(max_level + 1u, 0);
    rules.zero_difference.assign(max_level + 1u, 0);
    for (const auto& row : level_rules) {
        const auto level = row["level"].get<std::uint32_t>();
        if (level < 1 || level > max_level) continue;
        rules.gray[level] = static_cast<std::uint8_t>(row["gray_level"].get<std::uint32_t>());
        rules.zero_difference[level] = static_cast<std::uint8_t>(row["zero_difference"].get<std::uint32_t>());
    }
    for (std::uint32_t level = 1; level <= max_level; ++level) {
        if (rules.zero_difference[level] == 0) {
            content.add_error("s04_experience/xp_level_rules.json: no row for level " + std::to_string(level));
            ok = false;
        }
    }

    const std::string config_file = "s04_experience/xp_source_config.json";
    auto config = content.load(config_file);
    if (!config) return std::nullopt;
    try {
        const auto& c = *config;
        rules.rank_mult = c.at("rank_mult").get<std::vector<double>>();
        rules.explore_mult = c.at("explore_mult").get<double>();
        rules.explore_gray_mult = c.at("explore_gray_mult").get<double>();
        rules.gather_mult = c.at("gather_mult").get<double>();
        rules.group_mult = c.at("group_mult").get<std::vector<double>>();
        rules.group_range_tiles = c.at("group_range_tiles").get<float>();
        if (rules.group_mult.empty()) throw std::runtime_error("group_mult is empty");
        rules.craft_mult = c.at("craft_mult").get<double>();
        const auto colors = c.at("color_mult").get<std::vector<double>>();
        if (colors.size() != rules.color_mult.size()) throw std::runtime_error("color_mult needs 4 values");
        std::copy(colors.begin(), colors.end(), rules.color_mult.begin());
        rules.rest_rate_inn = c.at("rest_rate_inn").get<double>();
        rules.rest_period_hours = c.at("rest_period_hours").get<double>();
        rules.rest_rate_outside_mult = c.at("rest_rate_outside_mult").get<double>();
        rules.rest_cap_mult = c.at("rest_cap_mult").get<double>();
        for (const auto& [race, pct] : c.at("race_xp_bonus_pct").items()) {
            rules.race_xp_bonus_pct[static_cast<std::uint8_t>(std::stoul(race))] = pct.get<std::uint32_t>();
        }
        if (rules.rank_mult.empty() || rules.rest_period_hours <= 0.0) throw std::runtime_error("invalid values");
    } catch (const std::exception& e) {
        content.add_error(config_file + ": " + e.what());
        return std::nullopt;
    }

    if (!ok) return std::nullopt;
    return rules;
}

std::uint32_t XpRules::xp_for_next_level(std::uint8_t level) const {
    if (level < 1 || level >= max_level) return 0;
    return xp_to_next[level];
}

std::uint8_t XpRules::gray_level(std::uint8_t player_level) const {
    return gray[std::clamp<std::uint8_t>(player_level, 1, max_level)];
}

std::uint8_t XpRules::zd(std::uint8_t player_level) const {
    return zero_difference[std::clamp<std::uint8_t>(player_level, 1, max_level)];
}

std::uint32_t XpRules::race_bonus_pct(std::uint8_t race_id) const {
    auto it = race_xp_bonus_pct.find(race_id);
    return it == race_xp_bonus_pct.end() ? 0 : it->second;
}

std::uint32_t XpRules::creature_base_xp(std::uint8_t player_level, std::uint8_t creature_level) const {
    return creature_kill_xp(player_level, creature_level, 0, 1.0f);
}

std::uint32_t XpRules::creature_kill_xp(std::uint8_t player_level, std::uint8_t creature_level, std::uint8_t rank,
                                        float experience_modifier) const {
    if (creature_level <= gray_level(player_level)) return 0;
    double base = 0.0;
    if (creature_level >= player_level) {
        const int above = std::min(creature_level - player_level, 4);
        base = mxp(creature_level) * (1.0 + 0.05 * above);
    } else {
        const double below = player_level - creature_level;
        const double zero_diff = zd(player_level);
        if (below >= zero_diff) return 0;
        base = mxp(creature_level) * (1.0 - below / zero_diff);
    }
    const double rank_multiplier = rank < rank_mult.size() ? rank_mult[rank] : 1.0;
    return floor_xp(base * rank_multiplier * experience_modifier);
}

XpRules::Share XpRules::group_share(std::uint32_t creature_xp, std::size_t members, std::uint8_t level,
                                    std::uint32_t level_sum) const {
    if (members <= 1 || level_sum == 0) return {creature_xp, 0};
    const double part = static_cast<double>(creature_xp) * level / level_sum;
    const auto total = floor_xp(part * group_mult[std::min(members, group_mult.size()) - 1]);
    return {total, total - std::min(total, floor_xp(part))};
}

std::uint32_t XpRules::exploration_xp(std::uint8_t player_level, std::uint8_t region_level) const {
    double xp = explore_mult * mxp(region_level);
    if (region_level <= gray_level(player_level)) xp *= explore_gray_mult;
    return floor_xp(xp);
}

std::uint32_t XpRules::gathering_xp(std::uint8_t resource_level, DifficultyColor color) const {
    const auto index = static_cast<std::size_t>(color);
    if (index >= color_mult.size()) return 0;
    return floor_xp(color_mult[index] * gather_mult * mxp(resource_level));
}

std::uint32_t XpRules::crafting_xp(std::uint8_t recipe_level, DifficultyColor color) const {
    const auto index = static_cast<std::size_t>(color);
    if (index >= color_mult.size()) return 0;
    return floor_xp(color_mult[index] * craft_mult * mxp(recipe_level));
}

double XpRules::rest_cap(std::uint8_t level) const { return rest_cap_mult * xp_for_next_level(level); }

double XpRules::rest_gain(std::uint8_t level, std::uint64_t seconds, bool in_rest_area) const {
    const double per_second = rest_rate_inn * xp_for_next_level(level) / (rest_period_hours * 3600.0);
    return per_second * static_cast<double>(seconds) * (in_rest_area ? 1.0 : rest_rate_outside_mult);
}

}  // namespace tf::s04
