// Loot tables as data (docs/sistemas/12-botin.md, R1-R6) and the seeded roll.
//
// Like loot_template in the WoW emulators, but one JSON table per loot_id:
//
//   { "loot_id": 1, "source": "CREATURE", "comment": "Lobo gris",
//     "money_per_level": { "min": 0, "max": 0 },
//     "entries": [
//       { "item": 101, "chance": 60000, "min": 1, "max": 2 },          // 60 %, on its own
//       { "item": 201, "chance": 1000, "group": 1 },                   // group 1: at most one of these
//       { "item": 202, "chance": 0,    "group": 1 },                   //   chance 0 = share what is left
//       { "reference": 10001, "chance": 25000, "max": 1 },             // a shared table, processed whole
//       { "item": 901, "chance": 100000, "quest": 12 } ] }             // only if the owner has quest 12
//
// Chances are in thousandths of a percent: 100000 = 100 %. One namespace of
// loot ids for every source (creature, reference, battle...), so roll(id)
// works the same for 12, 16 and 18. This file knows nothing about the world:
// it can be tested alone.
#pragma once

#include "game/core/contracts/s12_loot.hpp"

#include <nlohmann/json.hpp>

#include <cstdint>
#include <functional>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace tf::loot {

constexpr std::uint32_t kChanceAlways = 100000;  // 100 %

struct LootEntry {
    std::uint32_t item = 0;       // item_template id, or 0 if this is a reference
    std::uint32_t reference = 0;  // loot_id of another table, or 0
    std::uint32_t chance = 0;     // thousandths of a percent
    std::uint32_t group = 0;      // 0 = rolled on its own; otherwise "one of" the group
    std::uint32_t min_count = 1;  // items only
    std::uint32_t max_count = 1;  // items: max stack; references: how many times the table is processed
    std::uint32_t quest = 0;      // only drops if the owner has this quest
    std::string min_game_version = "0.1";
};

struct LootTable {
    std::uint32_t loot_id = 0;
    std::string source;  // CREATURE, REFERENCE, BATTLE... (informative)
    std::string comment;
    std::uint32_t money_per_level_min = 0;  // copper per creature level, when 08 gives no money range
    std::uint32_t money_per_level_max = 0;
    std::vector<LootEntry> entries;
};

// Small deterministic generator (SplitMix64). std:: distributions differ
// between standard libraries; this gives the same loot everywhere for a seed.
class Rng {
public:
    explicit Rng(std::uint64_t seed) : state_(seed) {}
    std::uint64_t next();
    std::uint32_t below(std::uint32_t bound);                     // [0, bound)
    std::uint32_t between(std::uint32_t low, std::uint32_t high);  // [low, high]

private:
    std::uint64_t state_;
};

// "0.1" > "0.2"? Compares dotted versions number by number.
bool version_greater(const std::string& a, const std::string& b);

struct RollOptions {
    std::string realm_version = "0.1";             // entries with a higher min_game_version never drop (R5)
    std::function<bool(std::uint32_t)> has_quest;  // empty = quest items never drop
};

class LootTables {
public:
    // Adds the tables of one JSON file. Returns "" or the first error (with the file name).
    std::string add_file(const nlohmann::json& file, const std::string& file_name);
    // Checks the whole set: groups above 100 %, unknown or circular references (R3).
    std::string validate() const;
    // After the last file: puts each addition in its table and validates. Empty: all fine.
    std::string finish();

    const LootTable* find(std::uint32_t loot_id) const;
    std::size_t size() const { return tables_.size(); }
    // The item is in the table or in one it references (validate() has refused the circular ones).
    bool contains(std::uint32_t loot_id, std::uint32_t item) const;

    // Every item that drops, in table order (one LootItem per entry that dropped).
    std::vector<LootItem> roll(std::uint32_t loot_id, std::uint64_t seed, const RollOptions& options = {}) const;
    void roll_into(std::uint32_t loot_id, Rng& rng, const RollOptions& options, std::vector<LootItem>& out) const;

private:
    void roll_entry(const LootEntry& entry, Rng& rng, const RollOptions& options, std::vector<LootItem>& out) const;
    std::map<std::uint32_t, LootTable> tables_;
    std::vector<std::pair<std::uint32_t, LootEntry>> additions_;  // until finish()
};

}  // namespace tf::loot
