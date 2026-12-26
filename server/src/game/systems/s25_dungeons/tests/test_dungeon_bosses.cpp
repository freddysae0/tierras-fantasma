// The bosses of the game, played by one simulated person on the real server
// (docs/diseno/mazmorras.md, rules 2, 3 and 8): whoever leaves the areas wins,
// whoever stays in them dies. The other bosses, classes and groups are in
// tools/dungeon_run, which takes minutes.
#include "tests/support/dungeon_run.hpp"
#include "tests/tf_test.hpp"

#include <iostream>

namespace {

tf::test::BossRun fight_alone(const char* dungeon, int boss, bool dodges) {
    tf::test::DungeonRunSetup setup;
    setup.dungeon = dungeon;
    setup.classes = {1};
    setup.only_boss = boss;
    setup.dodges = dodges;
    setup.max_attempts = dodges ? 2 : 1;
    const auto result = tf::test::run_dungeon(setup);
    TF_CHECK(result.entered);
    TF_CHECK_EQ(result.bosses.size(), std::size_t(1));
    if (result.bosses.empty()) return {};
    const auto& run = result.bosses.front();
    std::cout << "\n    " << run.name << (dodges ? ", dodging: " : ", standing still: ") << (run.won ? "won" : "died") << " in " << run.seconds
              << " s, try " << run.attempts << ", " << run.areas_eaten << " blows of " << run.areas << " areas";
    TF_CHECK(run.areas > 0);
    return run;
}

}  // namespace

TF_TEST(dungeon_boss_first_of_all_is_won_dodging_and_lost_standing_still) {
    TF_CHECK(fight_alone("nao_sin_tripulacion", 1, true).won);
    TF_CHECK(!fight_alone("nao_sin_tripulacion", 1, false).won);
}

TF_TEST(dungeon_boss_last_of_all_is_won_dodging_and_lost_standing_still) {
    TF_CHECK(fight_alone("corazon_del_velo", 3, true).won);
    TF_CHECK(!fight_alone("corazon_del_velo", 3, false).won);
}
