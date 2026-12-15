// References between the real content files of different systems: an id that
// points to nothing is a service of the game that silently does nothing (S52:
// the instructors with a trainer_id without list). Each system validates its
// own files at startup; this looks across them.
#include "tests/tf_test.hpp"

#include <nlohmann/json.hpp>

#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <set>
#include <string>

using nlohmann::json;

namespace {

json read(const std::string& path) {
    std::ifstream in(std::filesystem::path(TF_DATA_DIR) / path);
    return json::parse(in);
}

std::set<std::uint32_t> ids(const json& rows, const char* key) {
    std::set<std::uint32_t> out;
    for (const auto& r : rows) out.insert(r.at(key).get<std::uint32_t>());
    return out;
}

bool has_flag(const json& creature, const char* flag) {
    for (const auto& f : creature.value("npc_flags", json::array())) {
        if (f == flag) return true;
    }
    return false;
}

}  // namespace

TF_TEST(content_references_between_systems_exist) {
    const json creatures = read("s08_creatures/creature_templates.json").at("templates");
    const json professions = read("s13_professions/professions.json");
    const json vendors = read("s11_economy/vendors.json").at("vendors");
    const json quests = read("s16_quests/quests.json").at("quests");
    const json recipes = read("s13_professions/recipes.json").at("recipes");
    const json supplies = read("s18_breaches/supplies.json").at("supplies");
    const auto items = ids(read("s09_items/items.json").at("items"), "entry");
    const auto trainers = ids(read("s06_spells/trainers.json").at("trainers"), "trainer_id");
    const auto menus = ids(read("s08_creatures/gossip_menus.json").at("menus"), "menu_id");
    const auto vendor_entries = ids(vendors, "creature_entry");
    const auto trade_teachers = ids(professions.at("trainers"), "creature_entry");
    json tables = json::array();
    for (const auto& file : std::filesystem::directory_iterator(std::filesystem::path(TF_DATA_DIR) / "s12_loot")) {
        const json data = read("s12_loot/" + file.path().filename().string());
        for (const auto& t : data.value("tables", json::array())) tables.push_back(t);
    }
    const auto loot = ids(tables, "loot_id");

    std::set<std::string> broken;
    auto check = [&](const std::set<std::uint32_t>& known, const json& r, const char* key, const std::string& where) {
        const auto id = r.value(key, 0u);
        if (id != 0 && !known.contains(id)) broken.insert(where + ": " + key + " " + std::to_string(id));
    };

    std::map<std::uint32_t, json> by_entry;
    for (const auto& c : creatures) {
        const auto entry = c.at("entry").get<std::uint32_t>();
        by_entry[entry] = c;
        const std::string where = "creature " + std::to_string(entry);
        check(trainers, c, "trainer_id", where);
        check(vendor_entries, c, "vendor_entry", where);
        check(menus, c, "gossip_menu_id", where);
        check(loot, c, "loot_id", where);
        check(loot, c, "skinning_loot_id", where);
        if (has_flag(c, "PROFESSION_TRAINER") && !trade_teachers.contains(entry)) broken.insert(where + ": teaches no profession");
    }
    auto npc = [&](std::uint32_t entry, const char* flag, const std::string& where) {
        if (!by_entry.contains(entry) || !has_flag(by_entry[entry], flag))
            broken.insert(where + ": creature " + std::to_string(entry) + " is not " + flag);
    };

    for (const auto& v : vendors) {
        const auto entry = v.at("creature_entry").get<std::uint32_t>();
        npc(entry, "VENDOR", "vendor");
        for (const auto& i : v.at("items")) check(items, i, "item_entry", "vendor " + std::to_string(entry));
    }
    for (const auto& t : professions.at("trainers")) npc(t.at("creature_entry").get<std::uint32_t>(), "PROFESSION_TRAINER", "profession trainer");
    for (const auto& t : tables) {
        for (const auto& e : t.at("entries")) {
            check(items, e, "item", "loot " + std::to_string(t.at("loot_id").get<std::uint32_t>()));
            check(loot, e, "reference", "loot " + std::to_string(t.at("loot_id").get<std::uint32_t>()));
        }
    }
    for (const auto& r : recipes) {
        const std::string where = "recipe " + std::to_string(r.at("recipe_id").get<std::uint32_t>());
        check(items, r, "result_item", where);
        check(items, r, "tool_item", where);
        for (const auto& reagent : r.at("reagents")) check(items, reagent, "item_id", where);
    }
    const json node_types = read("s13_professions/nodes.json").at("node_types");
    for (const auto& n : node_types) {
        for (const auto& l : n.at("loot")) check(items, l, "item_id", "gathering node");
    }
    for (const auto& q : quests) {
        const std::string where = "quest " + std::to_string(q.at("id").get<std::uint32_t>());
        npc(q.at("starter_npc").get<std::uint32_t>(), "QUEST_GIVER", where);
        npc(q.at("ender_npc").get<std::uint32_t>(), "QUEST_GIVER", where);
    }
    for (const auto& s : supplies) check(items, s, "item_id", "breach supply");

    // Known and pending (not part of S52). Remove each line when it is fixed:
    // the test also fails if one of these is no longer broken.
    const std::set<std::string> pending = {
        "creature 106: teaches no profession",  // 1302 already teaches herbalism
        "creature 116: teaches no profession",  // leatherworking comes in v0.2
        "breach supply: item_id 18002", "breach supply: item_id 18003",
        "breach supply: item_id 18005", "breach supply: item_id 18006",
    };
    for (const auto& b : broken) {
        if (!pending.contains(b)) std::cerr << "    broken: " << b << '\n';
    }
    for (const auto& p : pending) {
        if (!broken.contains(p)) std::cerr << "    no longer broken: " << p << '\n';
    }
    TF_CHECK(broken == pending);
}
