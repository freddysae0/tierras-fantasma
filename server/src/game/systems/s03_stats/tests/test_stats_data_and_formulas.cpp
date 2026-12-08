// Content tables and pure formulas of docs/sistemas/03-atributos-y-recursos.md.
#include "game/systems/s03_stats/formulas.hpp"
#include "game/systems/s03_stats/stats_data.hpp"
#include "tests/support/test_world.hpp"
#include "tests/tf_test.hpp"

#include <cmath>
#include <filesystem>
#include <fstream>

using namespace tf;
using namespace tf::s03;

namespace {

bool near(float a, float b) { return std::fabs(a - b) < 0.01f; }

StatsData load_real_data() {
    ContentStore content(TF_DATA_DIR);
    StatsData data;
    if (!data.load(content)) throw std::runtime_error("s03 data does not load");
    return data;
}

}  // namespace

TF_TEST(s03_data_loads_every_class_and_level_up_to_60) {
    const auto data = load_real_data();
    TF_CHECK_EQ(int(data.constants().max_level), 60);
    for (std::uint8_t class_id = 1; class_id <= 10; ++class_id) {
        TF_CHECK(data.class_info(class_id) != nullptr);
        TF_CHECK(data.level_stats(class_id, 1) != nullptr);
        TF_CHECK(data.level_stats(class_id, 60) != nullptr);
    }
    // Warrior level 1 straight from the spec table; level 60 extrapolated with the same growth.
    const auto* w1 = data.level_stats(1, 1);
    TF_CHECK_EQ(w1->base_health, 60u);
    TF_CHECK_EQ(w1->stats[2], 22);
    TF_CHECK_EQ(data.level_stats(1, 60)->base_health, 60u + 16u * 59u);
    TF_CHECK_EQ(data.level_stats(7, 30)->base_mana, 120u + 21u * 29u);
}

TF_TEST(s03_data_power_type_per_class_follows_the_spec) {
    const auto data = load_real_data();
    TF_CHECK(data.class_info(1)->power == PowerType::rage);    // Guerrero
    TF_CHECK(data.class_info(2)->power == PowerType::mana);    // Paladín
    TF_CHECK(data.class_info(3)->power == PowerType::focus);   // Cazador
    TF_CHECK(data.class_info(4)->power == PowerType::energy);  // Pícaro
    TF_CHECK(data.class_info(4)->secondary == SecondaryPower::advantage);
    TF_CHECK(data.class_info(9)->power == PowerType::mana);    // Druida (formas en v0.2)
    TF_CHECK(data.class_info(10)->power == PowerType::energy); // Monje
    TF_CHECK(data.class_info(10)->secondary == SecondaryPower::temper);
    const auto human = data.race_mods(1);
    TF_CHECK_EQ(human[static_cast<int>(Stat::spirit)], 1);
    TF_CHECK_EQ(data.race_mods(2)[static_cast<int>(Stat::strength)], 2);  // Enanos
}

// Case 4: a missing (Pícaro, 17) row stops the worldserver.
TF_TEST(s03_data_missing_class_level_row_aborts_startup) {
    const auto dir = std::filesystem::temp_directory_path() / "tf_tests" / "s03_missing_row";
    std::filesystem::remove_all(dir);
    std::filesystem::create_directories(dir);
    std::filesystem::copy(std::filesystem::path(TF_DATA_DIR) / "s03_stats", dir / "s03_stats");
    const auto path = dir / "s03_stats" / "class_level_stats.json";
    nlohmann::json table;
    {
        std::ifstream in(path);
        in >> table;
    }
    auto& rows = table["rows"];
    for (auto it = rows.begin(); it != rows.end(); ++it) {
        if ((*it)["class_id"] == 4 && (*it)["level"] == 17) {
            rows.erase(it);
            break;
        }
    }
    {
        std::ofstream out(path);
        out << table.dump();
    }
    test::TestWorld tw({"s03_stats"}, "World.DataDir = " + dir.generic_string() + "\n");
    TF_CHECK(!tw.installed_ok());
}

TF_TEST(s03_formula_health_and_mana_from_stamina_and_intellect) {
    // Case 1: warrior level 1 with Stamina 22 -> 60 + 20 + 10 x 2 = 100.
    TF_CHECK_EQ(max_health(60, 22, 0), 100u);
    // Case 3: Stamina exactly 20 -> base + 20.
    TF_CHECK_EQ(max_health(50, 20, 0), 70u);
    TF_CHECK_EQ(max_health(50, 0, -1000), 1u);  // R19: never below 1
    // Case 2: mage level 30 with Intellect 60 -> base + 20 + 15 x 40.
    TF_CHECK_EQ(max_mana(729, 60, 0), 729u + 20u + 600u);
}

TF_TEST(s03_formula_attack_power_and_ratings) {
    TF_CHECK_EQ(melee_attack_power(MeleeApFormula::strength_x2, 23, 20, 1), 2u * 23u + 2u - 20u);
    TF_CHECK_EQ(melee_attack_power(MeleeApFormula::strength, 5, 0, 1), 0u);  // minimum 0
    TF_CHECK_EQ(ranged_attack_power(RangedApFormula::agility_x2, 25, 1), 50u + 2u - 10u);
    // Case 18: 46 crit rating at level 30 with 23 points per 1 % -> +2 %.
    const auto data = load_real_data();
    TF_CHECK(near(data.points_per_percent(CombatRating::crit_melee, 30), 23.0f));
    TF_CHECK(near(rating_percent(46, data.points_per_percent(CombatRating::crit_melee, 30)), 2.0f));
}

TF_TEST(s03_formula_rage_from_hits_and_damage_taken) {
    Constants c;
    TF_CHECK_EQ(rage_from_hit(2600, false, false, c), 7);   // case 6: round(6.5)
    TF_CHECK_EQ(rage_from_hit(2600, false, true, c), 13);   // case 6, critical
    TF_CHECK_EQ(rage_from_hit(2600, true, false, c), 3);    // off hand: round(3.25)
    TF_CHECK_EQ(rage_from_damage_taken(30, 300, c), 5);     // case 7
    TF_CHECK_EQ(rage_from_damage_taken(200, 300, c), 15);   // case 7: cap
    TF_CHECK_EQ(rage_from_damage_taken(0, 300, c), 0);
}
