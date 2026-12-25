#include "game/systems/s12_loot/loot_tables.hpp"

#include <algorithm>
#include <set>
#include <sstream>

namespace tf::loot {

// ------------------------------------------------------------------ Rng ---

std::uint64_t Rng::next() {
    // SplitMix64 (public domain, Sebastiano Vigna).
    std::uint64_t z = (state_ += 0x9E3779B97F4A7C15ull);
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
    return z ^ (z >> 31);
}

std::uint32_t Rng::below(std::uint32_t bound) {
    if (bound == 0) return 0;
    return static_cast<std::uint32_t>(next() % bound);  // bias < 2^-32: irrelevant here
}

std::uint32_t Rng::between(std::uint32_t low, std::uint32_t high) {
    if (high <= low) return low;
    return low + below(high - low + 1);
}

// ------------------------------------------------------------- versions ---

namespace {

std::vector<std::uint32_t> version_parts(const std::string& version) {
    std::vector<std::uint32_t> parts;
    std::stringstream in(version);
    std::string piece;
    while (std::getline(in, piece, '.')) parts.push_back(piece.empty() ? 0u : static_cast<std::uint32_t>(std::stoul(piece)));
    return parts;
}

std::uint32_t u32_of(const nlohmann::json& object, const char* key, std::uint32_t fallback) {
    if (!object.contains(key)) return fallback;
    return object.at(key).get<std::uint32_t>();
}

// Reads one entry. Returns what is wrong with it, or nothing.
std::string read_entry(const nlohmann::json& e, const std::string& where, LootEntry& entry) {
    entry.item = u32_of(e, "item", 0);
    entry.reference = u32_of(e, "reference", 0);
    entry.chance = u32_of(e, "chance", 0);
    entry.group = u32_of(e, "group", 0);
    entry.min_count = u32_of(e, "min", 1);
    entry.max_count = u32_of(e, "max", entry.min_count);
    entry.quest = u32_of(e, "quest", 0);
    entry.min_game_version = e.value("min_game_version", std::string("0.1"));
    if ((entry.item == 0) == (entry.reference == 0)) return where + ": each entry needs an item or a reference (not both)";
    if (entry.chance > kChanceAlways) return where + ": chance above 100000";
    if (entry.group == 0 && entry.chance == 0) return where + ": chance 0 only makes sense inside a group";
    if (entry.max_count == 0 || entry.min_count > entry.max_count) return where + ": bad min/max";
    if (entry.reference != 0 && entry.quest != 0) return where + ": a reference cannot require a quest";
    return {};
}

}  // namespace

bool version_greater(const std::string& a, const std::string& b) {
    auto pa = version_parts(a);
    auto pb = version_parts(b);
    const std::size_t n = std::max(pa.size(), pb.size());
    pa.resize(n, 0);
    pb.resize(n, 0);
    return pa > pb;
}

// -------------------------------------------------------------- loading ---

std::string LootTables::add_file(const nlohmann::json& file, const std::string& file_name) {
    try {
        for (const auto& table_json : file.value("tables", nlohmann::json::array())) {
            LootTable table;
            table.loot_id = table_json.at("loot_id").get<std::uint32_t>();
            table.source = table_json.value("source", std::string("CREATURE"));
            table.comment = table_json.value("comment", std::string());
            if (table_json.contains("money_per_level")) {
                const auto& money = table_json.at("money_per_level");
                table.money_per_level_min = u32_of(money, "min", 0);
                table.money_per_level_max = u32_of(money, "max", 0);
            }
            const std::string where = file_name + ", loot_id " + std::to_string(table.loot_id);
            if (table.loot_id == 0) return file_name + ": loot_id 0 is not valid";
            if (tables_.contains(table.loot_id)) return where + ": loot_id repeated";
            if (table.money_per_level_min > table.money_per_level_max) return where + ": money_per_level min > max";

            for (const auto& e : table_json.value("entries", nlohmann::json::array())) {
                LootEntry entry;
                if (auto error = read_entry(e, where, entry); !error.empty()) return error;
                table.entries.push_back(entry);
            }
            tables_.emplace(table.loot_id, std::move(table));
        }
        // What a quest makes the creatures of others drop, without touching their file.
        for (const auto& addition : file.value("additions", nlohmann::json::array())) {
            const auto loot_id = addition.at("loot_id").get<std::uint32_t>();
            const std::string where = file_name + ", addition to loot_id " + std::to_string(loot_id);
            for (const auto& e : addition.at("entries")) {
                LootEntry entry;
                if (auto error = read_entry(e, where, entry); !error.empty()) return error;
                if (entry.group != 0) return where + ": an addition cannot be in a group";
                additions_.emplace_back(loot_id, entry);
            }
        }
    } catch (const std::exception& e) {
        return file_name + ": " + e.what();
    }
    return {};
}

std::string LootTables::finish() {
    for (const auto& [loot_id, entry] : additions_) {
        const auto it = tables_.find(loot_id);
        if (it == tables_.end()) return "addition to loot_id " + std::to_string(loot_id) + ", which does not exist";
        it->second.entries.push_back(entry);
    }
    additions_.clear();
    return validate();
}

std::string LootTables::validate() const {
    for (const auto& [id, table] : tables_) {
        std::map<std::uint32_t, std::uint32_t> group_sum;
        for (const auto& entry : table.entries) {
            if (entry.group != 0) group_sum[entry.group] += entry.chance;
            if (entry.reference != 0 && !tables_.contains(entry.reference)) {
                return "loot_id " + std::to_string(id) + ": unknown reference " + std::to_string(entry.reference);
            }
        }
        for (const auto& [group, sum] : group_sum) {
            if (sum > kChanceAlways) {
                return "loot_id " + std::to_string(id) + ", group " + std::to_string(group) + ": chances add up to " +
                       std::to_string(sum) + " (more than 100000)";
            }
        }
    }

    // Circular references: depth-first search with the tables on the current path.
    std::set<std::uint32_t> done;
    std::function<std::string(std::uint32_t, std::vector<std::uint32_t>&)> visit =
        [&](std::uint32_t id, std::vector<std::uint32_t>& path) -> std::string {
        if (std::find(path.begin(), path.end(), id) != path.end()) {
            std::string chain;
            for (auto step : path) chain += std::to_string(step) + " -> ";
            return "circular reference: " + chain + std::to_string(id);
        }
        if (done.contains(id)) return {};
        path.push_back(id);
        for (const auto& entry : tables_.at(id).entries) {
            if (entry.reference == 0) continue;
            if (auto error = visit(entry.reference, path); !error.empty()) return error;
        }
        path.pop_back();
        done.insert(id);
        return {};
    };
    for (const auto& [id, table] : tables_) {
        std::vector<std::uint32_t> path;
        if (auto error = visit(id, path); !error.empty()) return error;
    }
    return {};
}

bool LootTables::contains(std::uint32_t loot_id, std::uint32_t item) const {
    const LootTable* table = find(loot_id);
    if (!table) return false;
    return std::any_of(table->entries.begin(), table->entries.end(), [&](const LootEntry& e) {
        return e.reference != 0 ? contains(e.reference, item) : e.item == item;
    });
}

const LootTable* LootTables::find(std::uint32_t loot_id) const {
    auto it = tables_.find(loot_id);
    return it == tables_.end() ? nullptr : &it->second;
}

// --------------------------------------------------------------- rolling ---

std::vector<LootItem> LootTables::roll(std::uint32_t loot_id, std::uint64_t seed, const RollOptions& options) const {
    std::vector<LootItem> out;
    Rng rng(seed);
    roll_into(loot_id, rng, options, out);
    return out;
}

void LootTables::roll_entry(const LootEntry& entry, Rng& rng, const RollOptions& options, std::vector<LootItem>& out) const {
    if (entry.reference != 0) {
        for (std::uint32_t i = 0; i < entry.max_count; ++i) roll_into(entry.reference, rng, options, out);  // R4
        return;
    }
    out.push_back({entry.item, rng.between(entry.min_count, entry.max_count), entry.quest});
}

void LootTables::roll_into(std::uint32_t loot_id, Rng& rng, const RollOptions& options, std::vector<LootItem>& out) const {
    const LootTable* table = find(loot_id);
    if (!table) return;

    // Entries this realm and this owner may get; the rest do not exist for this roll.
    auto eligible = [&](const LootEntry& entry) {
        if (version_greater(entry.min_game_version, options.realm_version)) return false;  // R5
        if (entry.quest != 0 && !(options.has_quest && options.has_quest(entry.quest))) return false;
        return true;
    };

    // Ungrouped entries: each one on its own (R2).
    std::map<std::uint32_t, std::vector<const LootEntry*>> groups;
    for (const auto& entry : table->entries) {
        if (!eligible(entry)) continue;
        if (entry.group != 0) {
            groups[entry.group].push_back(&entry);
            continue;
        }
        if (rng.below(kChanceAlways) < entry.chance) roll_entry(entry, rng, options, out);
    }

    // Groups: at most one entry each. Explicit chances first; if none hits,
    // the entries with chance 0 share what is left equally (R2-R3).
    for (const auto& [group, entries] : groups) {
        const std::uint32_t roll = rng.below(kChanceAlways);
        std::uint32_t accumulated = 0;
        const LootEntry* picked = nullptr;
        std::vector<const LootEntry*> equal;
        for (const LootEntry* entry : entries) {
            if (entry->chance == 0) {
                equal.push_back(entry);
                continue;
            }
            accumulated += entry->chance;
            if (!picked && roll < accumulated) picked = entry;
        }
        if (!picked && !equal.empty()) picked = equal[rng.below(static_cast<std::uint32_t>(equal.size()))];
        if (picked) roll_entry(*picked, rng, options, out);
    }
}

}  // namespace tf::loot
