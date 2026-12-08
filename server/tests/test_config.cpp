#include "tf_test.hpp"

#include "common/config.hpp"

#include <string>

TF_TEST(config_reads_values_comments_and_spaces) {
    tf::Config cfg;
    cfg.parse(R"(# comment line
Realm.Name =  Brumaria
World.TickMs=50   # trailing comment

Feature.Enabled = true
)");
    TF_CHECK_EQ(cfg.get_string("Realm.Name", "x"), std::string("Brumaria"));
    TF_CHECK_EQ(cfg.get_int("World.TickMs", 0), 50);
    TF_CHECK_EQ(cfg.get_bool("Feature.Enabled", false), true);
    TF_CHECK(cfg.errors().empty());
}

TF_TEST(config_returns_defaults_for_missing_keys) {
    tf::Config cfg;
    cfg.parse("A = 1\n");
    TF_CHECK_EQ(cfg.get_string("Missing", "fallback"), std::string("fallback"));
    TF_CHECK_EQ(cfg.get_int("Missing", 7), 7);
    TF_CHECK_EQ(cfg.get_bool("Missing", true), true);
}

TF_TEST(config_invalid_values_fall_back_and_are_reported) {
    tf::Config cfg;
    cfg.parse("World.TickMs = fast\nFeature.Enabled = maybe\n");
    TF_CHECK_EQ(cfg.get_int("World.TickMs", 50), 50);
    TF_CHECK_EQ(cfg.get_bool("Feature.Enabled", false), false);
    TF_CHECK_EQ(cfg.errors().size(), std::size_t(2));
}

TF_TEST(config_reports_lines_without_equals) {
    tf::Config cfg;
    cfg.parse("this line is wrong\nA = 1\n");
    TF_CHECK_EQ(cfg.errors().size(), std::size_t(1));
    TF_CHECK_EQ(cfg.get_int("A", 0), 1);
}

TF_TEST(config_accepts_bool_spellings) {
    tf::Config cfg;
    cfg.parse("A = 1\nB = 0\nC = yes\nD = no\nE = FALSE\n");
    TF_CHECK(cfg.get_bool("A", false));
    TF_CHECK(!cfg.get_bool("B", true));
    TF_CHECK(cfg.get_bool("C", false));
    TF_CHECK(!cfg.get_bool("D", true));
    TF_CHECK(!cfg.get_bool("E", true));
}
