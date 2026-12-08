// Content of system 02: shared/data/characters.json + server/data/s02_characters/.
#include "game/core/content.hpp"
#include "game/systems/s02_characters/character_data.hpp"
#include "tests/tf_test.hpp"

#include <map>
#include <set>

using namespace tf;
using tf::characters::CharacterData;

namespace {

CharacterData load_real_data(std::vector<std::string>& errors) {
    ContentStore shared(TF_SHARED_DATA_DIR);
    ContentStore server(TF_DATA_DIR);
    CharacterData data;
    auto characters = shared.load("characters.json");
    auto starts = server.load("s02_characters/start_positions.json");
    auto names = server.load("s02_characters/names.json");
    for (const auto& e : shared.errors()) errors.push_back(e);
    for (const auto& e : server.errors()) errors.push_back(e);
    if (characters && starts && names) data.load(*characters, *starts, *names, errors);
    return data;
}

}  // namespace

TF_TEST(s02_data_loads_without_errors) {
    std::vector<std::string> errors;
    auto data = load_real_data(errors);
    TF_CHECK(errors.empty());
    TF_CHECK_EQ(data.races().size(), 8u);
    TF_CHECK_EQ(data.classes().size(), 10u);
    for (const auto& [id, klass] : data.classes()) TF_CHECK(klass.enabled);  // the 10 classes in v0.1
    for (const auto& [id, race] : data.races()) TF_CHECK(data.start(id) != nullptr);
}

TF_TEST(s02_data_race_decides_faction) {
    std::vector<std::string> errors;
    auto data = load_real_data(errors);
    for (int race : {1, 2, 3, 4}) TF_CHECK(data.race(static_cast<std::uint8_t>(race)) && data.race(static_cast<std::uint8_t>(race))->faction == Faction::seal);
    for (int race : {5, 6, 7, 8}) TF_CHECK(data.race(static_cast<std::uint8_t>(race)) && data.race(static_cast<std::uint8_t>(race))->faction == Faction::veil);
}

// Copy of the table "qué clases puede ser cada raza" of docs/lore/razas.md.
// If the lore changes, this test and characters.json change together.
TF_TEST(s02_data_race_class_table_matches_lore) {
    std::vector<std::string> errors;
    auto data = load_real_data(errors);
    const std::map<int, std::set<int>> lore = {
        {1, {1, 2, 3, 4, 5, 7, 8, 10}}, {2, {1, 2, 3, 5, 6, 10}}, {3, {1, 3, 4, 5, 7, 9}}, {4, {1, 4, 5, 7, 8}},
        {5, {1, 3, 6, 8, 10}},          {6, {1, 3, 6, 9, 10}},    {7, {1, 3, 4, 7, 8}},    {8, {1, 2, 4, 5, 7, 8, 10}},
    };
    for (int race = 1; race <= 8; ++race) {
        for (int klass = 1; klass <= 10; ++klass) {
            const bool expected = lore.at(race).contains(klass);
            TF_CHECK_EQ(data.allowed(static_cast<std::uint8_t>(race), static_cast<std::uint8_t>(klass)), expected);
        }
    }
    // Each faction can play the 10 classes.
    for (Faction faction : {Faction::seal, Faction::veil}) {
        std::set<int> classes;
        for (const auto& [race_id, race] : data.races()) {
            if (race.faction != faction) continue;
            for (int klass = 1; klass <= 10; ++klass) {
                if (data.allowed(race_id, static_cast<std::uint8_t>(klass))) classes.insert(klass);
            }
        }
        TF_CHECK_EQ(classes.size(), 10u);
    }
}

TF_TEST(s02_data_name_lists_are_keys) {
    std::vector<std::string> errors;
    auto data = load_real_data(errors);
    const auto& reserved = data.name_filter().reserved;
    TF_CHECK(std::find(reserved.begin(), reserved.end(), std::string("admin")) != reserved.end());
    TF_CHECK(!data.name_filter().words.empty());
}
