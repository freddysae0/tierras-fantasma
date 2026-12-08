// Formulas and data of docs/sistemas/04-experiencia-y-niveles.md (S1-S2):
// curve, gray level, ZD, creature XP by level difference and rank, other sources.
#include "game/systems/s04_experience/xp_rules.hpp"
#include "tests/support/temp_dir.hpp"
#include "tests/tf_test.hpp"

#include <filesystem>
#include <fstream>

using namespace tf;
using namespace tf::s04;

namespace {

XpRules real_rules() {
    ContentStore content(TF_DATA_DIR);
    auto rules = XpRules::load(content, 60);
    if (!rules) throw std::runtime_error("s04 data does not load");
    return *rules;
}

}  // namespace

TF_TEST(xp_formulas_curve_matches_the_spec) {
    const auto rules = real_rules();
    TF_CHECK_EQ(rules.xp_for_next_level(1), 400u);
    TF_CHECK_EQ(rules.xp_for_next_level(10), 7600u);
    TF_CHECK_EQ(rules.xp_for_next_level(29), 44300u);
    TF_CHECK_EQ(rules.xp_for_next_level(59), 209800u);
    TF_CHECK_EQ(rules.xp_for_next_level(60), 0u);  // max level
    std::uint64_t total = 0;
    for (std::uint8_t level = 1; level < 60; ++level) total += rules.xp_for_next_level(level);
    TF_CHECK_EQ(total, 4084700ull);
}

TF_TEST(xp_formulas_gray_level_and_zd) {
    const auto rules = real_rules();
    TF_CHECK_EQ(rules.gray_level(5), 0u);
    TF_CHECK_EQ(rules.gray_level(20), 13u);
    TF_CHECK_EQ(rules.gray_level(45), 35u);
    TF_CHECK_EQ(rules.gray_level(60), 51u);
    TF_CHECK_EQ(rules.zd(1), 5u);
    TF_CHECK_EQ(rules.zd(20), 11u);
    TF_CHECK_EQ(rules.zd(60), 17u);
}

TF_TEST(xp_creature_cases_of_the_spec) {
    const auto rules = real_rules();
    TF_CHECK_EQ(rules.creature_base_xp(1, 1), 50u);     // case 1
    TF_CHECK_EQ(rules.creature_base_xp(10, 13), 126u);  // case 2
    TF_CHECK_EQ(rules.creature_base_xp(10, 16), 150u);  // case 2, capped at +4
    TF_CHECK_EQ(rules.creature_base_xp(20, 15), 65u);   // case 3
    TF_CHECK_EQ(rules.creature_base_xp(20, 13), 0u);    // case 4, gray
    TF_CHECK_EQ(rules.creature_base_xp(5, 1), 10u);     // case 5
    TF_CHECK_EQ(rules.creature_kill_xp(10, 10, 1, 1.0f), 190u);  // case 6, elite
    TF_CHECK_EQ(rules.creature_kill_xp(10, 10, 3, 1.0f), 475u);  // boss x5
    TF_CHECK_EQ(rules.creature_kill_xp(10, 10, 0, 0.5f), 47u);   // template modifier, floor
}

TF_TEST(xp_formulas_other_sources) {
    const auto rules = real_rules();
    TF_CHECK_EQ(rules.exploration_xp(10, 10), 285u);   // 3 x MXP(10)
    TF_CHECK_EQ(rules.exploration_xp(20, 13), 33u);    // gray region: 10 % of 330
    TF_CHECK_EQ(rules.gathering_xp(10, DifficultyColor::orange), 38u);  // 0.4 x 95
    TF_CHECK_EQ(rules.gathering_xp(10, DifficultyColor::green), 19u);
    TF_CHECK_EQ(rules.gathering_xp(10, DifficultyColor::gray), 0u);     // case 12
    TF_CHECK_EQ(rules.crafting_xp(10, DifficultyColor::yellow), 42u);   // 0.75 x 0.6 x 95
    TF_CHECK_EQ(rules.race_bonus_pct(1), 5u);
    TF_CHECK_EQ(rules.race_bonus_pct(2), 0u);
}

TF_TEST(xp_formulas_rest_rates) {
    const auto rules = real_rules();
    TF_CHECK_EQ(static_cast<int>(rules.rest_gain(10, 16 * 3600, true) + 1e-6), 760);   // case 13, inn
    TF_CHECK_EQ(static_cast<int>(rules.rest_gain(10, 16 * 3600, false) + 1e-6), 190);  // outside
    TF_CHECK_EQ(static_cast<int>(rules.rest_cap(10)), 11400);
    TF_CHECK_EQ(static_cast<int>(rules.rest_cap(60)), 0);
}

TF_TEST(xp_missing_curve_row_aborts_loading) {
    const auto dir = tf::test::temp_dir("s04_missing_row");
    std::filesystem::create_directories(dir / "s04_experience");
    for (const char* file : {"xp_level_rules.json", "xp_source_config.json"}) {
        std::filesystem::copy_file(std::filesystem::path(TF_DATA_DIR) / "s04_experience" / file, dir / "s04_experience" / file);
    }
    nlohmann::json curve;
    std::ifstream(std::filesystem::path(TF_DATA_DIR) / "s04_experience" / "player_xp_for_level.json") >> curve;
    auto& levels = curve["levels"];
    levels.erase(levels.begin() + 16);  // level 17 (case 18)
    std::ofstream(dir / "s04_experience" / "player_xp_for_level.json") << curve.dump();

    ContentStore content(dir);
    TF_CHECK(!XpRules::load(content, 60).has_value());
    bool mentions_17 = false;
    for (const auto& e : content.errors()) mentions_17 |= e.find("level 17") != std::string::npos;
    TF_CHECK(mentions_17);

    ContentStore lower(dir);  // with a lower cap, level 17 is not needed
    TF_CHECK(XpRules::load(lower, 17).has_value());
}
