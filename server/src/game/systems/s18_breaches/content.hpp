// Content of system 18 as data (server/data/s18_breaches/*.json), parsed once
// in install() into typed structs.
#pragma once

#include "game/core/content.hpp"
#include "game/core/entity.hpp"
#include "game/systems/s18_breaches/formula.hpp"

#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace tf::breaches {

struct CategoryData {
    std::uint16_t category_id = 0;
    std::string name;
    std::int64_t base_fortification = 0;  // contribution units (×1000 in the formula)
    std::uint32_t loot_table_win = 0;
    std::uint32_t loot_table_loss = 0;
};

struct BrechaData {
    std::uint32_t brecha_id = 0;
    std::string name;  // player-facing, Spanish ("la Brecha de…")
    std::uint32_t region_id = 0;
    std::uint16_t category_id = 0;
    Faction initial_owner = Faction::none;
    std::vector<Faction> borders;
    std::vector<std::uint32_t> adjacent;
};

enum class SupplySide : std::uint8_t { any, attack, defense };

struct SupplyData {
    std::uint32_t item_id = 0;
    std::string group;
    Faction faction = Faction::none;  // none = any
    SupplySide side = SupplySide::any;
    std::int64_t bonus_milli = 0;
};

struct HonorData {
    std::uint32_t kill_base = 20;
    std::vector<std::uint32_t> dr_steps{100, 75, 50, 25, 0};
    float group_range_tiles = 40.0f;
    std::int64_t res_grace_s = 60;
    std::uint32_t daily_victims_cap = 50;
    std::uint32_t kill_trade_threshold = 10;
    std::uint32_t dishonor_penalty = 50;
    std::vector<std::uint32_t> civilian_creature_entries;
};

struct ChroniclePhrase {
    std::string situation;
    Faction side = Faction::none;  // none = any
    std::uint32_t weight = 1;
    std::string text;
};

struct ChronicleData {
    std::string seal_name = "el Sello";
    std::string veil_name = "el Velo";
    std::vector<ChroniclePhrase> phrases;
};

struct BreachContent {
    std::map<std::uint16_t, CategoryData> categories;
    std::map<std::uint32_t, BrechaData> brechas;
    std::map<std::uint32_t, SupplyData> supplies;
    Formula formula;
    HonorData honor;
    ChronicleData chronicle;
    std::uint32_t estimate_plenty_from = 5;
    std::uint32_t estimate_many_from = 15;
};

// Loads every file; nullopt (with the reason in content.errors()) if any is missing or invalid.
std::optional<BreachContent> load_breach_content(ContentStore& content);
// Just the formula file (formula_vN.json), for tests and replays.
std::optional<Formula> load_formula(ContentStore& content, std::uint16_t version);

Faction faction_from_code(const std::string& code);

}  // namespace tf::breaches
