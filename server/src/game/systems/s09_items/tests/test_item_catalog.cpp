// Templates, validation and class proficiencies (docs/sistemas/09-objetos.md
// R8, R9, R13, R14, R27, R30; test cases 3, 4, 5).
#include "game/systems/s09_items/tests/items_test_support.hpp"
#include "tests/tf_test.hpp"

#include <chrono>
#include <random>
#include <set>

using namespace tf;
using namespace tf::test::s09;
using nlohmann::json;

namespace {

bool has_error_about(const std::vector<std::string>& errors, const std::string& needle) {
    for (const auto& e : errors) {
        if (e.find(needle) != std::string::npos) return true;
    }
    return false;
}

// A valid one-hand sword with entry 9001, to break one field at a time.
json sword_9001() {
    return {{"entry", 9001}, {"item_class", 2}, {"item_subclass", 0}, {"quality", 1}, {"item_level", 5},
            {"inventory_type", 13}, {"stack_size", 1}, {"damage_min", 2}, {"damage_max", 4}, {"weapon_speed_ms", 2000}};
}

std::vector<std::string> load_with(json extra_item, const char* version = "0.1", bool with_text = true,
                                   tf::s09::ItemCatalog* out = nullptr) {
    auto files = real_catalog_files();
    files.items["items"].push_back(extra_item);
    if (with_text) files.texts["items"][extra_item["entry"].dump()] = {{"name", "Prueba"}, {"description", ""}};
    tf::s09::ItemCatalog catalog;
    std::vector<std::string> errors;
    catalog.load(files, version, errors);
    if (out) *out = std::move(catalog);
    return errors;
}

}  // namespace

TF_TEST(items_catalog_loads_real_data) {
    test::TestWorld tw({"s09_items"});
    TF_CHECK(tw.installed_ok());
    auto& items = items_of(tw);
    const ItemInfo* sword = items.info(100);
    TF_CHECK(sword != nullptr);
    if (!sword) return;
    TF_CHECK_EQ(sword->name, std::string("Espada corta de hierro"));
    TF_CHECK(sword->quality == ItemQuality::common);
    TF_CHECK_EQ(sword->item_class, 2);
    TF_CHECK_EQ(sword->inventory_type, 13);
    TF_CHECK(sword->damage_min > 0 && sword->damage_max > sword->damage_min);
    TF_CHECK(sword->max_durability > 0);
    TF_CHECK(items.info(424242) == nullptr);
}

TF_TEST(items_catalog_covers_the_content_up_to_60) {
    tf::s09::ItemCatalog catalog;
    std::vector<std::string> errors;
    TF_CHECK(catalog.load(real_catalog_files(), "0.1", errors));
    TF_CHECK(errors.empty());
    std::set<int> weapon_subclasses, armor_subclasses;
    int consumables = 0, materials = 0, junk = 0, bags = 0, tools = 0, hearth = 0, uncommon = 0, rare = 0;
    catalog.for_each([&](const ItemInfo& item) {
        if (item.item_class == 2) weapon_subclasses.insert(item.item_subclass);
        if (item.item_class == 3) armor_subclasses.insert(item.item_subclass);
        if (item.item_class == 0) ++consumables;
        if (item.item_class == 4) ++materials;
        if (item.quality == ItemQuality::poor) ++junk;
        if (item.bag_slots > 0) ++bags;
        if (item.item_class == 6) ++tools;
        if (item.use_effect_id == 1) ++hearth;
        if (item.quality == ItemQuality::uncommon) ++uncommon;
        if (item.quality == ItemQuality::rare) ++rare;
        TF_CHECK(item.required_level <= 60);
    });
    TF_CHECK_EQ(weapon_subclasses.size(), 14u);  // every weapon type
    for (int sub : {0, 1, 2, 3, 4, 5}) TF_CHECK(armor_subclasses.contains(sub));
    TF_CHECK(consumables >= 5);
    TF_CHECK(materials >= 10);
    TF_CHECK(junk >= 5);
    TF_CHECK(bags >= 3);
    TF_CHECK(tools >= 5);
    TF_CHECK_EQ(hearth, 1);
    TF_CHECK(uncommon >= 10);
    TF_CHECK(rare >= 100);  // named pieces of the zones
    const ItemInfo* insignia = catalog.find(1);
    TF_CHECK(insignia && insignia->bonding == static_cast<std::uint8_t>(ItemBonding::on_pickup) && insignia->max_count == 1);
}

TF_TEST(items_catalog_rejects_invalid_templates) {
    TF_CHECK(load_with(sword_9001()).empty());  // the base is valid

    auto quality7 = sword_9001();
    quality7["quality"] = 7;
    TF_CHECK(has_error_about(load_with(quality7), "plantilla 9001: calidad 7"));

    auto stack0 = sword_9001();
    stack0["stack_size"] = 0;
    TF_CHECK(has_error_about(load_with(stack0), "plantilla 9001: stack_size debe ser al menos 1"));

    auto stack20 = sword_9001();
    stack20["stack_size"] = 20;
    TF_CHECK(has_error_about(load_with(stack20), "plantilla 9001: un objeto equipable"));

    auto wrong_slot = sword_9001();
    wrong_slot["inventory_type"] = 5;  // a sword on the chest
    TF_CHECK(has_error_about(load_with(wrong_slot), "plantilla 9001: la ranura 5"));

    auto bad_subclass = sword_9001();
    bad_subclass["item_subclass"] = 40;
    TF_CHECK(has_error_about(load_with(bad_subclass), "plantilla 9001: subclase 40"));

    TF_CHECK(has_error_about(load_with(sword_9001(), "0.1", false), "plantilla 9001: no tiene nombre"));

    auto negative = sword_9001();
    negative["buy_price"] = -5;
    TF_CHECK(has_error_about(load_with(negative), "plantilla 9001: 'buy_price'"));

    auto bad_stat = sword_9001();
    bad_stat["stats"] = json::array({{{"type", "strength"}, {"value", 3}}});
    TF_CHECK(has_error_about(load_with(bad_stat), "plantilla 9001: estadística"));

    auto duplicate = sword_9001();
    duplicate["entry"] = 100;
    TF_CHECK(has_error_about(load_with(duplicate), "plantilla 100: entry repetido"));
}

TF_TEST(items_rare_and_epic_are_valid_from_this_version) {
    for (int quality : {3, 4}) {
        auto item = sword_9001();
        item["quality"] = quality;
        tf::s09::ItemCatalog catalog;
        TF_CHECK(load_with(item, "0.1", true, &catalog).empty());  // R30
        TF_CHECK(catalog.find(9001) != nullptr);
    }
}

TF_TEST(items_templates_are_hidden_until_their_version) {
    auto rare = sword_9001();
    rare["quality"] = 3;
    rare["min_game_version"] = "0.2";
    tf::s09::ItemCatalog v01, v02;
    TF_CHECK(load_with(rare, "0.1", true, &v01).empty());
    TF_CHECK(v01.find(9001) == nullptr);  // R31: never handed out in 0.1
    TF_CHECK_EQ(v01.hidden_count(), 1u);
    TF_CHECK(load_with(rare, "0.2", true, &v02).empty());
    TF_CHECK(v02.find(9001) != nullptr);
}

TF_TEST(items_world_refuses_to_start_with_a_bad_template) {
    // Unique folder per process: other agents run the tests at the same time.
    std::random_device random;
    const auto dir = std::filesystem::temp_directory_path() /
                     ("tf_s09_" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()) + "_" +
                      std::to_string(random()));
    std::filesystem::create_directories(dir / "s09_items");
    auto files = real_catalog_files();
    files.items["items"][0]["quality"] = 7;
    const std::pair<const char*, const json*> out[] = {{"items.json", &files.items},
                                                       {"item_texts.es-ES.json", &files.texts},
                                                       {"proficiency.json", &files.proficiency},
                                                       {"durability.json", &files.durability}};
    for (const auto& [name, data] : out) std::ofstream(dir / "s09_items" / name) << data->dump();

    {
        test::TestWorld tw({"s09_items"}, "World.DataDir = " + dir.generic_string());
        TF_CHECK(!tw.installed_ok());
    }
    std::filesystem::remove_all(dir);
}

TF_TEST(items_proficiency_by_class_and_upgrade_level) {
    test::TestWorld tw({"s09_items"});
    auto& items = items_of(tw);
    auto c1 = tw.connect(), c2 = tw.connect(), c3 = tw.connect(), c4 = tw.connect(), c5 = tw.connect();
    Player& priest = tw.spawn_player(c1, {.name = "Clerigo", .class_id = 5, .level = 10});
    Player& warrior = tw.spawn_player(c2, {.name = "Guerrera", .class_id = 1, .level = 39});
    Player& hunter = tw.spawn_player(c3, {.name = "Cazador", .class_id = 3, .level = 39});
    Player& mage = tw.spawn_player(c4, {.name = "Maga", .class_id = 7, .level = 10});
    Player& young = tw.spawn_player(c5, {.name = "Novato", .class_id = 1, .level = 5});

    // Case 4: a priest cannot wield a sword, but can a staff.
    TF_CHECK(!items.can_use(priest, 100));
    TF_CHECK(items.can_use(priest, 108));
    TF_CHECK(!items.can_use(priest, 230));  // no shields
    TF_CHECK(items.can_use(warrior, 230));

    // Case 5: plate and mail at the upgrade level (40).
    TF_CHECK(!items.can_use(warrior, 260));
    TF_CHECK(!items.can_use(hunter, 220));
    warrior.level = 40;
    hunter.level = 40;
    TF_CHECK(items.can_use(warrior, 260));
    TF_CHECK(items.can_use(hunter, 220));

    // Held in off-hand only for some classes; jewelry for everybody.
    TF_CHECK(!items.can_use(young, 235));
    TF_CHECK(items.can_use(mage, 235));
    TF_CHECK(items.can_use(priest, 240));

    // Required level.
    TF_CHECK(!items.can_use(young, 120));
    young.level = 6;
    TF_CHECK(items.can_use(young, 120));

    // Non-equippable items only check the level.
    TF_CHECK(items.can_use(priest, 300));
    TF_CHECK(!items.can_use(priest, 424242));
}
