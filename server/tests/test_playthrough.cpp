// A character of each side plays the first ten levels by itself with the real
// data (odd/tasks/juego-completo.md, S3 and S4). The whole way to 60 and the
// end of the story take minutes: tools/playthrough does that.
#include "tf_test.hpp"
#include "tools/playthrough/playthrough.hpp"

#include <iostream>

namespace {

void plays_the_first_ten_levels(std::uint8_t race, std::uint8_t class_id, int branch) {
    tf::playthrough::Options options;
    options.race = race;
    options.class_id = class_id;
    options.branch = branch;
    options.until_level = 10;
    options.max_hours = 20;
    const auto report = tf::playthrough::play(options);
    TF_CHECK_EQ(static_cast<int>(report.level), 10);
    TF_CHECK(report.quests >= 10);
    TF_CHECK(report.quest_xp_pct() >= 30.0);           // with quests, not only killing
    TF_CHECK(report.longest_stall_minutes <= 45.0);
    TF_CHECK(report.problems.empty());
    if (report.level != 10 || !report.problems.empty() || report.longest_stall_minutes > 45.0) tf::playthrough::print(std::cerr, options, report);
}

}  // namespace

TF_TEST(playthrough_a_human_of_the_seal_reaches_level_10) { plays_the_first_ten_levels(1, 1, 0); }
TF_TEST(playthrough_a_troll_of_the_veil_reaches_level_10) { plays_the_first_ten_levels(6, 3, 1); }
