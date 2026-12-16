#include "game/systems/s03_stats/stats_data.hpp"

#include "common/log.hpp"

#include <algorithm>
#include <stdexcept>

namespace tf::s03 {

namespace {

using nlohmann::json;

constexpr const char* kFolder = "s03_stats/";
constexpr std::array<const char*, 5> kStatNames = {"strength", "agility", "stamina", "intellect", "spirit"};
constexpr std::array<const char*, kCombatRatingCount> kRatingNames = {
    "CRIT_MELEE", "CRIT_RANGED", "CRIT_SPELL", "HASTE", "HIT_MELEE", "HIT_SPELL", "DODGE", "PARRY", "BLOCK"};

PowerType parse_power(const std::string& code) {
    if (code == "mana") return PowerType::mana;
    if (code == "rage") return PowerType::rage;
    if (code == "energy") return PowerType::energy;
    if (code == "focus") return PowerType::focus;
    throw std::runtime_error("unknown power_type " + code);
}

SecondaryPower parse_secondary(const std::string& code) {
    if (code == "none") return SecondaryPower::none;
    if (code == "advantage") return SecondaryPower::advantage;
    if (code == "temper") return SecondaryPower::temper;
    throw std::runtime_error("unknown secondary_power " + code);
}

MeleeApFormula parse_melee(const std::string& code) {
    if (code == "strength_x2") return MeleeApFormula::strength_x2;
    if (code == "strength_agility") return MeleeApFormula::strength_agility;
    if (code == "strength") return MeleeApFormula::strength;
    throw std::runtime_error("unknown melee_ap " + code);
}

RangedApFormula parse_ranged(const std::string& code) {
    if (code == "agility_x2") return RangedApFormula::agility_x2;
    if (code == "agility") return RangedApFormula::agility;
    if (code == "none") return RangedApFormula::none;
    throw std::runtime_error("unknown ranged_ap " + code);
}

OnEvent parse_on_event(const std::string& code) {
    if (code == "keep") return OnEvent::keep;
    if (code == "zero") return OnEvent::zero;
    if (code == "max") return OnEvent::max;
    throw std::runtime_error("unknown on_login/on_resurrect " + code);
}

PowerInfo parse_power_info(const json& row) {
    PowerInfo p;
    p.max_default = row.at("max_default").get<std::uint32_t>();
    p.max_cap = row.at("max_cap").get<std::uint32_t>();
    p.mode = row.at("regen_mode").get<std::string>() == "continuous" ? RegenMode::continuous : RegenMode::tick;
    p.regen_per_second = row.at("regen_per_second").get<float>();
    p.decay_per_tick = row.at("decay_per_tick").get<float>();
    p.decay_delay_ms = row.at("decay_delay_ms").get<std::uint32_t>();
    p.spend_pause_ms = row.at("spend_pause_ms").get<std::uint32_t>();
    p.on_login = parse_on_event(row.at("on_login").get<std::string>());
    p.on_resurrect = parse_on_event(row.at("on_resurrect").get<std::string>());
    return p;
}

}  // namespace

bool StatsData::load(ContentStore& content) {
    bool ok = true;
    auto file = [&](const char* name) -> std::optional<json> {
        auto data = content.load(std::string(kFolder) + name);
        if (!data) {
            log::error("content.invalid", {{"system", "s03_stats"}, {"file", name}});
            ok = false;
        }
        return data;
    };
    auto fail = [&](const char* name, const std::exception& e) {
        log::error("content.invalid", {{"system", "s03_stats"}, {"file", name}, {"error", e.what()}});
        content.add_error(std::string(kFolder) + name + ": " + e.what());
        ok = false;
    };

    if (auto data = file("power_types.json")) {
        try {
            const auto& c = data->at("constants");
            constants_.regen_tick_ms = c.at("regen_tick_ms").get<std::uint32_t>();
            constants_.combat_mana_regen_pct = c.at("combat_mana_regen_pct").get<float>();
            constants_.sitting_regen_mult = c.at("sitting_regen_mult").get<float>();
            constants_.base_crit_pct = c.at("base_crit_pct").get<float>();
            constants_.base_spell_crit_pct = c.at("base_spell_crit_pct").get<float>();
            constants_.base_dodge_pct = c.at("base_dodge_pct").get<float>();
            constants_.base_parry_pct = c.at("base_parry_pct").get<float>();
            constants_.base_block_pct = c.at("base_block_pct").get<float>();
            constants_.unarmed_speed_ms = c.at("unarmed_speed_ms").get<std::uint32_t>();
            constants_.rage_per_weapon_second = c.at("rage_per_weapon_second").get<float>();
            constants_.rage_offhand_factor = c.at("rage_offhand_factor").get<float>();
            constants_.rage_taken_factor = c.at("rage_taken_factor").get<float>();
            constants_.rage_taken_max_per_hit = c.at("rage_taken_max_per_hit").get<std::uint32_t>();
            constants_.creature_ooc_health_regen_pct = c.at("creature_ooc_health_regen_pct").get<float>();
            constants_.stand_changes_per_second = c.at("stand_changes_per_second").get<std::uint32_t>();
            constants_.max_level = c.at("max_level").get<std::uint8_t>();
            if (constants_.regen_tick_ms == 0 || constants_.max_level == 0) throw std::runtime_error("zero tick or level");
            for (const auto& row : data->at("power_types")) {
                const auto code = row.at("code").get<std::string>();
                if (code == "advantage") secondaries_[1] = parse_power_info(row);
                else if (code == "temper") secondaries_[2] = parse_power_info(row);
                else powers_[static_cast<std::size_t>(parse_power(code))] = parse_power_info(row);
            }
        } catch (const std::exception& e) { fail("power_types.json", e); }
    }

    if (auto data = file("classes.json")) {
        try {
            for (const auto& row : data->at("classes")) {
                ClassInfo c;
                c.class_id = row.at("class_id").get<std::uint8_t>();
                c.power = parse_power(row.at("power_type").get<std::string>());
                c.secondary = parse_secondary(row.at("secondary_power").get<std::string>());
                c.can_parry = row.at("can_parry").get<bool>();
                c.can_block = row.at("can_block").get<bool>();
                c.melee_ap = parse_melee(row.at("melee_ap").get<std::string>());
                c.ranged_ap = parse_ranged(row.at("ranged_ap").get<std::string>());
                c.hp_regen_base = row.at("hp_regen_base").get<float>();
                c.hp_regen_spirit_coef = row.at("hp_regen_spirit_coef").get<float>();
                c.mana_regen_spirit_coef = row.at("mana_regen_spirit_coef").get<float>();
                c.power_regen_mult = row.at("power_regen_mult").get<float>();
                classes_[c.class_id] = c;
            }
        } catch (const std::exception& e) { fail("classes.json", e); }
    }

    if (auto data = file("races.json")) {
        try {
            for (const auto& row : data->at("races")) {
                std::array<std::int32_t, 5> mods{};
                for (std::size_t i = 0; i < kStatNames.size(); ++i) mods[i] = row.at(kStatNames[i]).get<std::int32_t>();
                races_[row.at("race_id").get<std::uint8_t>()] = mods;
            }
        } catch (const std::exception& e) { fail("races.json", e); }
    }

    if (auto data = file("class_level_stats.json")) {
        try {
            for (const auto& row : data->at("rows")) {
                LevelStats s;
                s.base_health = row.at("base_health").get<std::uint32_t>();
                s.base_mana = row.at("base_mana").get<std::uint32_t>();
                for (std::size_t i = 0; i < kStatNames.size(); ++i) s.stats[i] = row.at(kStatNames[i]).get<std::int32_t>();
                levels_[key(row.at("class_id").get<std::uint8_t>(), row.at("level").get<std::uint8_t>())] = s;
            }
        } catch (const std::exception& e) { fail("class_level_stats.json", e); }
    }

    if (auto data = file("stat_conversion.json")) {
        try {
            for (const auto& row : data->at("rows")) {
                Conversion c{row.at("agi_per_crit").get<float>(), row.at("int_per_spell_crit").get<float>(),
                             row.at("agi_per_dodge").get<float>()};
                conversions_[key(row.at("class_id").get<std::uint8_t>(), row.at("level").get<std::uint8_t>())] = c;
            }
        } catch (const std::exception& e) { fail("stat_conversion.json", e); }
    }

    if (auto data = file("combat_ratings.json")) {
        try {
            const auto& table = data->at("points_per_percent");
            for (std::size_t i = 0; i < kRatingNames.size(); ++i) {
                ratings_[i] = table.at(kRatingNames[i]).get<std::vector<float>>();
                const bool positive = std::all_of(ratings_[i].begin(), ratings_[i].end(), [](float v) { return v > 0; });
                if (ratings_[i].size() != constants_.max_level || !positive) {
                    throw std::runtime_error(std::string(kRatingNames[i]) + ": needs one positive value per level");
                }
            }
        } catch (const std::exception& e) { fail("combat_ratings.json", e); }
    }

    if (auto data = file("creature_level_stats.json")) {
        try {
            creature_levels_.assign(constants_.max_level, {});
            std::vector<bool> seen(constants_.max_level, false);
            for (const auto& row : data->at("rows")) {
                const auto level = row.at("level").get<std::uint8_t>();
                if (level < 1 || level > constants_.max_level) continue;
                creature_levels_[level - 1] = {row.at("base_health").get<std::uint32_t>(), row.at("base_mana").get<std::uint32_t>(),
                                               row.at("base_armor").get<std::uint32_t>(), row.at("attack_power").get<std::uint32_t>()};
                seen[level - 1] = true;
            }
            if (std::find(seen.begin(), seen.end(), false) != seen.end()) throw std::runtime_error("missing levels");
        } catch (const std::exception& e) { fail("creature_level_stats.json", e); }
    }

    if (auto data = file("creature_ranks.json")) {
        try {
            for (const auto& row : data->at("ranks")) {
                ranks_[row.at("rank").get<std::uint8_t>()] = {row.at("health_mult").get<float>(), row.at("mana_mult").get<float>()};
            }
        } catch (const std::exception& e) { fail("creature_ranks.json", e); }
    }

    // R2: every valid class needs a row for every level (case 4 of the spec).
    for (const auto& [class_id, info] : classes_) {
        for (int level = 1; level <= constants_.max_level; ++level) {
            const auto l = static_cast<std::uint8_t>(level);
            if (!levels_.contains(key(class_id, l))) {
                log::error("content.stats_missing", {{"class", class_id}, {"class_level", level}, {"table", "player_class_level_stats"}});
                content.add_error("s03_stats: missing player_class_level_stats " + std::to_string(class_id) + "/" + std::to_string(level));
                ok = false;
            }
            if (!conversions_.contains(key(class_id, l))) {
                log::error("content.stats_missing", {{"class", class_id}, {"class_level", level}, {"table", "stat_conversion"}});
                content.add_error("s03_stats: missing stat_conversion " + std::to_string(class_id) + "/" + std::to_string(level));
                ok = false;
            }
        }
    }
    if (classes_.empty()) ok = false;
    return ok;
}

std::uint8_t StatsData::clamp_level(std::uint8_t level) const {
    return std::clamp<std::uint8_t>(level, 1, constants_.max_level);
}

const ClassInfo* StatsData::class_info(std::uint8_t class_id) const {
    auto it = classes_.find(class_id);
    return it == classes_.end() ? nullptr : &it->second;
}

const LevelStats* StatsData::level_stats(std::uint8_t class_id, std::uint8_t level) const {
    auto it = levels_.find(key(class_id, clamp_level(level)));
    return it == levels_.end() ? nullptr : &it->second;
}

std::array<std::int32_t, 5> StatsData::race_mods(std::uint8_t race_id) const {
    auto it = races_.find(race_id);
    return it == races_.end() ? std::array<std::int32_t, 5>{} : it->second;
}

Conversion StatsData::conversion(std::uint8_t class_id, std::uint8_t level) const {
    auto it = conversions_.find(key(class_id, clamp_level(level)));
    return it == conversions_.end() ? Conversion{} : it->second;
}

float StatsData::points_per_percent(CombatRating rating, std::uint8_t level) const {
    const auto& table = ratings_[static_cast<std::size_t>(rating)];
    if (table.empty()) return 0.0f;
    return table[std::min<std::size_t>(clamp_level(level), table.size()) - 1];
}

CreatureLevel StatsData::creature_level(std::uint8_t level) const {
    if (creature_levels_.empty()) return {};
    return creature_levels_[std::min<std::size_t>(clamp_level(level), creature_levels_.size()) - 1];
}

RankMultiplier StatsData::rank(std::uint8_t rank) const {
    auto it = ranks_.find(rank);
    return it == ranks_.end() ? RankMultiplier{} : it->second;
}

}  // namespace tf::s03
