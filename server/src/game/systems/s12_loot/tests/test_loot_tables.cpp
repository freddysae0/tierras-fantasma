// Loot tables (docs/sistemas/12-botin.md, R2-R5 and test cases 1-3, 22):
// loading, validation and the seeded roll, without a world.
#include "game/core/content.hpp"
#include "game/systems/s12_loot/loot_tables.hpp"
#include "tests/tf_test.hpp"

#include <map>

using namespace tf;
using namespace tf::loot;
using nlohmann::json;

namespace {

LootTables tables_from(const json& file) {
    LootTables tables;
    const auto error = tables.add_file(file, "test.json");
    TF_CHECK_EQ(error, std::string());
    TF_CHECK_EQ(tables.validate(), std::string());
    return tables;
}

std::string load_error(const json& file) {
    LootTables tables;
    auto error = tables.add_file(file, "test.json");
    return error.empty() ? tables.validate() : error;
}

}  // namespace

TF_TEST(loot_table_group_of_100_percent_always_drops_one_with_right_frequencies) {
    auto tables = tables_from(json::parse(R"({ "tables": [ { "loot_id": 1, "entries": [
        { "item": 10, "chance": 50000, "group": 1 },
        { "item": 11, "chance": 30000, "group": 1 },
        { "item": 12, "chance": 20000, "group": 1 } ] } ] })"));
    std::map<std::uint32_t, int> seen;
    const int rolls = 10000;
    bool always_one = true;
    for (int seed = 0; seed < rolls; ++seed) {
        auto items = tables.roll(1, static_cast<std::uint64_t>(seed) * 7919u + 1u);
        if (items.size() != 1) always_one = false;
        if (!items.empty()) ++seen[items[0].item_id];
    }
    TF_CHECK(always_one);
    auto share = [&](std::uint32_t item) { return static_cast<double>(seen[item]) / rolls; };
    TF_CHECK(share(10) > 0.48 && share(10) < 0.52);
    TF_CHECK(share(11) > 0.28 && share(11) < 0.32);
    TF_CHECK(share(12) > 0.18 && share(12) < 0.22);
}

TF_TEST(loot_table_equal_chance_entries_share_what_is_left) {
    auto tables = tables_from(json::parse(R"({ "tables": [ { "loot_id": 1, "entries": [
        { "item": 10, "chance": 50000, "group": 1 },
        { "item": 11, "chance": 0, "group": 1 },
        { "item": 12, "chance": 0, "group": 1 } ] } ] })"));
    std::map<std::uint32_t, int> seen;
    for (int seed = 1; seed <= 10000; ++seed) {
        auto items = tables.roll(1, static_cast<std::uint64_t>(seed));
        TF_CHECK_EQ(items.size(), std::size_t(1));
        if (!items.empty()) ++seen[items[0].item_id];
    }
    TF_CHECK(seen[11] > 2300 && seen[11] < 2700);
    TF_CHECK(seen[12] > 2300 && seen[12] < 2700);
}

TF_TEST(loot_table_same_seed_same_loot_and_counts_in_range) {
    auto tables = tables_from(json::parse(R"({ "tables": [ { "loot_id": 1, "entries": [
        { "item": 10, "chance": 40000, "min": 2, "max": 5 },
        { "item": 11, "chance": 60000 },
        { "item": 12, "chance": 0, "group": 3 },
        { "item": 13, "chance": 0, "group": 3 } ] } ] })"));
    bool same = true;
    bool counts_ok = true;
    for (std::uint64_t seed = 1; seed < 500; ++seed) {
        auto a = tables.roll(1, seed);
        auto b = tables.roll(1, seed);
        if (a.size() != b.size()) same = false;
        for (std::size_t i = 0; i < a.size() && i < b.size(); ++i) {
            if (a[i].item_id != b[i].item_id || a[i].count != b[i].count) same = false;
            if (a[i].item_id == 10 && (a[i].count < 2 || a[i].count > 5)) counts_ok = false;
        }
    }
    TF_CHECK(same);
    TF_CHECK(counts_ok);
}

TF_TEST(loot_table_reference_is_processed_whole_max_count_times) {
    auto tables = tables_from(json::parse(R"({ "tables": [
        { "loot_id": 1, "entries": [ { "reference": 100, "chance": 100000, "max": 3 } ] },
        { "loot_id": 100, "source": "REFERENCE", "entries": [
            { "item": 20, "chance": 100000 }, { "item": 21, "chance": 100000 } ] } ] })"));
    auto items = tables.roll(1, 42);
    TF_CHECK_EQ(items.size(), std::size_t(6));
    int twenties = 0;
    for (const auto& item : items) twenties += item.item_id == 20 ? 1 : 0;
    TF_CHECK_EQ(twenties, 3);
}

TF_TEST(loot_table_rejects_groups_above_100_and_circular_or_unknown_references) {
    const auto over = load_error(json::parse(R"({ "tables": [ { "loot_id": 7, "entries": [
        { "item": 10, "chance": 70000, "group": 2 }, { "item": 11, "chance": 50000, "group": 2 } ] } ] })"));
    TF_CHECK(over.find("loot_id 7") != std::string::npos);
    TF_CHECK(over.find("group 2") != std::string::npos);

    const auto circular = load_error(json::parse(R"({ "tables": [
        { "loot_id": 1, "entries": [ { "reference": 2, "chance": 100000 } ] },
        { "loot_id": 2, "entries": [ { "reference": 3, "chance": 100000 } ] },
        { "loot_id": 3, "entries": [ { "reference": 1, "chance": 100000 } ] } ] })"));
    TF_CHECK(circular.find("circular") != std::string::npos);

    const auto unknown = load_error(json::parse(R"({ "tables": [
        { "loot_id": 1, "entries": [ { "reference": 99, "chance": 100000 } ] } ] })"));
    TF_CHECK(unknown.find("unknown reference 99") != std::string::npos);

    TF_CHECK(!load_error(json::parse(R"({ "tables": [ { "loot_id": 1, "entries": [ { "chance": 5 } ] } ] })")).empty());
    TF_CHECK(!load_error(json::parse(R"({ "tables": [ { "loot_id": 1, "entries": [ { "item": 3, "chance": 100001 } ] } ] })")).empty());
}

TF_TEST(loot_table_skips_future_versions_and_quest_items_without_the_quest) {
    auto tables = tables_from(json::parse(R"({ "tables": [ { "loot_id": 1, "entries": [
        { "item": 10, "chance": 100000 },
        { "item": 11, "chance": 100000, "min_game_version": "0.2" },
        { "item": 12, "chance": 100000, "quest": 5 } ] } ] })"));
    auto plain = tables.roll(1, 3);
    TF_CHECK_EQ(plain.size(), std::size_t(1));  // no 0.2 item in a 0.1 realm, no quest item without the quest

    RollOptions with_quest;
    with_quest.has_quest = [](std::uint32_t quest) { return quest == 5; };
    TF_CHECK_EQ(tables.roll(1, 3, with_quest).size(), std::size_t(2));

    RollOptions future;
    future.realm_version = "0.2";
    TF_CHECK_EQ(tables.roll(1, 3, future).size(), std::size_t(2));
    TF_CHECK(version_greater("0.10", "0.9"));
    TF_CHECK(!version_greater("0.1", "0.1"));
}

TF_TEST(loot_table_quests_add_entries_to_the_table_of_any_creature) {
    LootTables tables;
    TF_CHECK_EQ(tables.add_file(json::parse(R"({ "additions": [ { "loot_id": 1, "entries": [ { "item": 6000, "chance": 100000, "quest": 7 } ] } ] })"), "a.json"), std::string());
    TF_CHECK_EQ(tables.add_file(json::parse(R"({ "tables": [ { "loot_id": 1, "entries": [ { "item": 10, "chance": 100000 } ] } ] })"), "b.json"), std::string());
    TF_CHECK_EQ(tables.finish(), std::string());
    TF_CHECK_EQ(tables.roll(1, 5).size(), std::size_t(1));  // nobody has the quest

    LootTables orphan;
    orphan.add_file(json::parse(R"({ "additions": [ { "loot_id": 9, "entries": [ { "item": 6000, "chance": 100000 } ] } ] })"), "a.json");
    TF_CHECK(!orphan.finish().empty());
}

TF_TEST(loot_table_real_data_loads_and_has_the_breach_tables) {
    ContentStore content(TF_DATA_DIR);
    LootTables tables;
    for (const auto& file : content.list("s12_loot")) {
        auto json_file = content.load(file);
        TF_CHECK(json_file.has_value());
        if (json_file) TF_CHECK_EQ(tables.add_file(*json_file, file), std::string());
    }
    TF_CHECK_EQ(tables.finish(), std::string());
    for (std::uint32_t id : {1801u, 1802u, 1803u, 1804u}) TF_CHECK(tables.find(id) != nullptr);
    TF_CHECK(!tables.roll(1801, 9).empty());  // a won battle always gives something

    // Every loot_id of the creature templates (08) has a table.
    if (auto creatures = content.load_merged("s08_creatures/creature_templates.json")) {
        const auto& rows = creatures->is_array() ? *creatures : creatures->at("templates");
        for (const auto& row : rows) {
            const auto id = row.value("loot_id", 0u);
            if (id != 0 && !tables.find(id)) TF_CHECK_EQ(id, 0u);
        }
    }
}

// Used by the quest areas: which creatures carry what a quest asks for.
TF_TEST(loot_table_knows_what_it_can_drop) {
    auto tables = tables_from(json::parse(R"({ "tables": [ { "loot_id": 1, "entries": [
        { "item": 10, "chance": 100 },
        { "item": 11, "chance": 0, "group": 1 } ] } ] })"));
    TF_CHECK(tables.contains(1, 10));
    TF_CHECK(tables.contains(1, 11));
    TF_CHECK(!tables.contains(1, 12));
    TF_CHECK(!tables.contains(2, 10));
}
