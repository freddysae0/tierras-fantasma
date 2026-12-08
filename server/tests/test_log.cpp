#include "tf_test.hpp"

#include "common/log.hpp"

#include <string>

using tf::log::Field;

TF_TEST(log_escapes_json_special_characters) {
    TF_CHECK_EQ(tf::log::json_escape("plain"), std::string("plain"));
    TF_CHECK_EQ(tf::log::json_escape("a\"b"), std::string("a\\\"b"));
    TF_CHECK_EQ(tf::log::json_escape("back\\slash"), std::string("back\\\\slash"));
    TF_CHECK_EQ(tf::log::json_escape("line\nbreak\ttab"), std::string("line\\nbreak\\ttab"));
    TF_CHECK_EQ(tf::log::json_escape(std::string("\x01", 1)), std::string("\\u0001"));
}

TF_TEST(log_line_is_one_json_object_with_standard_fields) {
    const std::string line = tf::log::format_line("2026-12-08T10:00:00.000Z", tf::log::Level::info, "worldserver",
                                                  "server.started", {Field("realm", "Brumaria"), Field("tick_ms", 50)});
    TF_CHECK_EQ(line, std::string(R"({"ts":"2026-12-08T10:00:00.000Z","level":"info","service":"worldserver",)"
                                  R"("event":"server.started","realm":"Brumaria","tick_ms":50})"));
}

TF_TEST(log_fields_keep_their_json_types) {
    const std::string line = tf::log::format_line("t", tf::log::Level::warn, "s", "e",
                                                  {Field("ok", true), Field("ratio", 0.5), Field("count", -3)});
    TF_CHECK(line.find(R"("ok":true)") != std::string::npos);
    TF_CHECK(line.find(R"("ratio":0.5)") != std::string::npos);
    TF_CHECK(line.find(R"("count":-3)") != std::string::npos);
    TF_CHECK(line.find(R"("level":"warn")") != std::string::npos);
}

TF_TEST(log_parses_level_names) {
    TF_CHECK(tf::log::parse_level("debug") == tf::log::Level::debug);
    TF_CHECK(tf::log::parse_level("error") == tf::log::Level::error);
    TF_CHECK(!tf::log::parse_level("loud").has_value());
}
