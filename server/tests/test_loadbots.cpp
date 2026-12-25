// Rules of the load bots (server/tools/loadbots/bot_rules.hpp).
#include "tf_test.hpp"

#include "tools/loadbots/bot_rules.hpp"

#include <set>

using namespace tf::load;

TF_TEST(loadbots_direction_points_to_the_target) {
    TF_CHECK_EQ(static_cast<int>(direction_to(0, 0)), 0);
    TF_CHECK_EQ(static_cast<int>(direction_to(0, -5)), 1);   // north: y grows down
    TF_CHECK_EQ(static_cast<int>(direction_to(5, -5)), 2);
    TF_CHECK_EQ(static_cast<int>(direction_to(5, 0)), 3);
    TF_CHECK_EQ(static_cast<int>(direction_to(5, 5)), 4);
    TF_CHECK_EQ(static_cast<int>(direction_to(0, 5)), 5);
    TF_CHECK_EQ(static_cast<int>(direction_to(-5, 5)), 6);
    TF_CHECK_EQ(static_cast<int>(direction_to(-5, 0)), 7);
    TF_CHECK_EQ(static_cast<int>(direction_to(-5, -5)), 8);
}

TF_TEST(loadbots_names_are_unique_letters_of_valid_length) {
    std::set<std::string> names;
    for (std::size_t i = 0; i < 2000; ++i) {
        const auto name = character_name(i);
        TF_CHECK(name.size() >= 3 && name.size() <= 12);
        TF_CHECK(name[0] >= 'A' && name[0] <= 'Z');
        names.insert(name);
    }
    TF_CHECK_EQ(names.size(), 2000u);
    TF_CHECK(character_name(7, 1) != character_name(7));
    TF_CHECK_EQ(account_name(7), std::string("carga0007"));
    TF_CHECK_EQ(account_name(12345), std::string("carga12345"));
}

TF_TEST(loadbots_percentile_is_the_nearest_rank) {
    std::vector<float> none;
    TF_CHECK_EQ(percentile(none, 95), 0.0);
    std::vector<float> samples;
    for (int i = 100; i >= 1; --i) samples.push_back(static_cast<float>(i));
    TF_CHECK_EQ(percentile(samples, 50), 50.0);
    TF_CHECK_EQ(percentile(samples, 95), 95.0);
    TF_CHECK_EQ(percentile(samples, 100), 100.0);
}
