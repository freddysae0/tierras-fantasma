#include "tf_test.hpp"

#include "common/log.hpp"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <set>
#include <string>
#include <vector>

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

// S44 of odd/tasks/calidad-del-juego.md: a repeated key makes JSON readers keep
// only the last value, and a character's level hid the severity.
TF_TEST(log_line_never_repeats_a_key) {
    const std::string line = tf::log::format_line("t", tf::log::Level::info, "s", "e",
                                                  {Field("level", 7), Field("guid", 1), Field("guid", 2), Field("guid", 3)});
    TF_CHECK_EQ(line, std::string(R"({"ts":"t","level":"info","service":"s","event":"e",)"
                                  R"("level_":7,"guid":1,"guid_":2,"guid__":3})"));
}

namespace {

// The keys of the fields of a log call, {{"key", value}, ...}, from its opening
// parenthesis.
std::vector<std::string> keys_of_call(const std::string& code, std::size_t open) {
    std::vector<std::string> keys;
    int parens = 0, braces = 0;
    for (std::size_t i = open; i < code.size(); ++i) {
        const char c = code[i];
        if (c == '"') {
            std::string text;
            for (++i; i < code.size() && code[i] != '"'; ++i) {
                if (code[i] == '\\') ++i;
                text += code[i];
            }
            const auto before = code.find_last_not_of(" \t\r\n", i - text.size() - 2);
            if (parens == 1 && braces == 2 && code[before] == '{') keys.push_back(text);
        } else if (c == '(') {
            ++parens;
        } else if (c == ')') {
            if (--parens == 0) break;
        } else if (c == '{') {
            ++braces;
        } else if (c == '}') {
            --braces;
        }
    }
    return keys;
}

}  // namespace

// Reads the code, so it also covers the events that no test emits.
TF_TEST(log_events_use_neither_reserved_nor_repeated_keys) {
    const std::set<std::string> reserved{"ts", "level", "service", "event"};
    std::size_t fields = 0;
    for (const auto& file : std::filesystem::recursive_directory_iterator(std::filesystem::path(TF_DATA_DIR).parent_path() / "src")) {
        if (file.path().extension() != ".cpp" && file.path().extension() != ".hpp") continue;
        std::ifstream in(file.path(), std::ios::binary);
        const std::string code{std::istreambuf_iterator<char>(in), {}};
        for (const std::string call : {"log::debug(", "log::info(", "log::warn(", "log::error(", "log::emit("}) {
            for (auto at = code.find(call); at != std::string::npos; at = code.find(call, at + 1)) {
                std::set<std::string> seen;
                for (const auto& key : keys_of_call(code, at + call.size() - 1)) {
                    ++fields;
                    if (!reserved.contains(key) && seen.insert(key).second) continue;
                    const auto line = std::count(code.begin(), code.begin() + static_cast<std::ptrdiff_t>(at), '\n') + 1;
                    tf::test::report_failure(file.path().string().c_str(), static_cast<int>(line), "log key \"" + key + "\" is reserved or repeated");
                }
            }
        }
    }
    TF_CHECK(fields > 100);  // it did find the calls
}
