// Pure rules and content of system 13: colours, skill-up chances, success
// formula, the seeded generator and the data files.
#include "game/systems/s13_professions/tests/s13_fixture.hpp"
#include "tests/tf_test.hpp"

#include <cmath>
#include <set>

using namespace tf;
using namespace tf::s13;

TF_TEST(professions_rules_colours_follow_the_thresholds) {
    // Case 6 of the spec: yellow 100, green 120, grey 140.
    TF_CHECK(difficulty(90, 100, 120, 140) == Difficulty::orange);
    TF_CHECK(difficulty(100, 100, 120, 140) == Difficulty::yellow);
    TF_CHECK(difficulty(125, 100, 120, 140) == Difficulty::green);
    TF_CHECK(difficulty(140, 100, 120, 140) == Difficulty::gray);
    TF_CHECK_EQ(skill_up_chance(90, 100, 120, 140), 1.0);
    TF_CHECK_EQ(skill_up_chance(130, 100, 120, 140), 0.25);
    TF_CHECK_EQ(skill_up_chance(140, 100, 120, 140), 0.0);
}

TF_TEST(professions_rules_skill_up_frequency_matches_over_10000_seeds) {
    int ups = 0;
    for (std::uint64_t seed = 1; seed <= 10'000; ++seed) {
        Rng rng(mix_seed(7, seed));
        if (rng.unit() < skill_up_chance(130, 100, 120, 140)) ++ups;
    }
    TF_CHECK(ups > 2300 && ups < 2700);  // 25 % +- 2 points
}

TF_TEST(professions_rules_success_chance_is_capped_and_gnomes_get_5_points) {
    TF_CHECK_EQ(craft_success_pct(75, 10, 10, 0), 75u);
    TF_CHECK_EQ(craft_success_pct(75, 20, 10, 0), 85u);
    TF_CHECK_EQ(craft_success_pct(75, 10, 10, 5), 80u);    // gnome
    TF_CHECK_EQ(craft_success_pct(75, 200, 100, 5), 98u);  // case 15: never above 98 %
    TF_CHECK_EQ(craft_success_pct(0, 1, 50, 0), 0u);

    // Case 14: over 10.000 rolls the gnome succeeds 5 points more often.
    int human = 0, gnome = 0;
    for (std::uint64_t seed = 1; seed <= 10'000; ++seed) {
        Rng a(mix_seed(1, seed)), b(mix_seed(2, seed));
        if (a.chance_pct(craft_success_pct(75, 10, 10, 0))) ++human;
        if (b.chance_pct(craft_success_pct(75, 10, 10, 5))) ++gnome;
    }
    const double diff = (gnome - human) / 100.0;
    TF_CHECK(diff > 3.0 && diff < 7.0);
}

TF_TEST(professions_rules_failure_loses_half_rounded_up_and_rolls_replay) {
    TF_CHECK_EQ(fail_loss(3), 2u);  // case 13: 3 bars -> 2 lost
    TF_CHECK_EQ(fail_loss(1), 1u);
    TF_CHECK_EQ(fail_loss(6), 3u);

    Rng a(99), b(99);
    for (int i = 0; i < 100; ++i) TF_CHECK_EQ(a.next(), b.next());  // case 16: same seed, same rolls
    Rng c(5);
    for (int i = 0; i < 1000; ++i) {
        const auto v = c.between(2, 4);
        TF_CHECK(v >= 2 && v <= 4);
    }
}

TF_TEST(professions_content_loads_and_references_items_of_the_catalog) {
    s13::test::Fixture f;
    TF_CHECK(f.tw.installed_ok());
    const auto& catalog = f.impl().catalog();
    TF_CHECK(catalog.profession(s13::test::kMining) && catalog.profession(s13::test::kAlchemy));
    TF_CHECK_EQ(catalog.rank(1)->max_skill, std::uint16_t{75});
    TF_CHECK_EQ(catalog.rank(4)->max_skill, std::uint16_t{300});

    // Every item the content uses exists in 09's catalog.
    auto items = f.tw.world().content().load_merged("s09_items/items.json");
    TF_CHECK(items.has_value());
    std::set<std::uint32_t> known;
    if (items) {
        for (const auto& row : (*items)["items"]) known.insert(row["entry"].get<std::uint32_t>());
    }
    for (const auto& [id, recipe] : catalog.recipes()) {
        TF_CHECK(known.contains(recipe.result_item));
        if (recipe.tool_item) TF_CHECK(known.contains(recipe.tool_item));
        for (const auto& reagent : recipe.reagents) TF_CHECK(known.contains(reagent.item_id));
    }
    for (std::uint32_t type = 1; type <= 5; ++type) {
        for (const auto& loot : catalog.node_type(type)->loot) TF_CHECK(known.contains(loot.item_id));
    }
    TF_CHECK(known.contains(catalog.profession(s13::test::kMining)->tool_item));

    // Breach supplies are marked in the data (18 consumes them).
    TF_CHECK(f.professions->is_battle_supply(18001));
    TF_CHECK(f.professions->is_battle_supply(18004));
    TF_CHECK(!f.professions->is_battle_supply(304));
}

TF_TEST(professions_content_modifiers_by_race_and_class) {
    s13::test::Fixture f;
    const auto& catalog = f.impl().catalog();
    const auto& herbalism = *catalog.profession(s13::test::kHerbalism);
    const auto& mining = *catalog.profession(s13::test::kMining);
    const auto& alchemy = *catalog.profession(s13::test::kAlchemy);
    TF_CHECK_EQ(catalog.modifier(ModifierKind::extra_yield_pct, 3, 1, herbalism), 5);   // elf
    TF_CHECK_EQ(catalog.modifier(ModifierKind::extra_yield_pct, 1, 9, herbalism), 10);  // druid
    TF_CHECK_EQ(catalog.modifier(ModifierKind::extra_yield_pct, 1, 1, herbalism), 0);   // human
    TF_CHECK_EQ(catalog.modifier(ModifierKind::extra_yield_pct, 3, 1, mining), 0);
    TF_CHECK_EQ(catalog.modifier(ModifierKind::craft_success_pts, 4, 1, alchemy), 5);  // gnome
    TF_CHECK_EQ(catalog.modifier(ModifierKind::craft_success_pts, 4, 1, mining), 0);
}
