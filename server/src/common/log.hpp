// Structured logging: one JSON object per line ("wide events").
//
//   tf::log::info("server.started", {{"realm", "Brumaria"}, {"tick_ms", 50}});
//   -> {"ts":"...","level":"info","service":"worldserver","event":"server.started","realm":"Brumaria","tick_ms":50}
//
// "ts", "level" (the severity), "service" and "event" are reserved: an event
// that has a level of its own calls it "character_level", "unit_level"... A
// test reads every log call to check it.
//
// Never log personal data (passwords, tokens, emails, IPs, chat text).
#pragma once

#include <cstdint>
#include <initializer_list>
#include <optional>
#include <ostream>
#include <string>
#include <string_view>
#include <type_traits>

namespace tf::log {

enum class Level { debug = 0, info = 1, warn = 2, error = 3 };

std::optional<Level> parse_level(std::string_view name);
const char* level_name(Level level);
std::string json_escape(std::string_view text);

// A key plus a value already encoded as JSON.
class Field {
public:
    Field(std::string_view key, std::string_view value);
    Field(std::string_view key, const char* value) : Field(key, std::string_view(value)) {}
    Field(std::string_view key, const std::string& value) : Field(key, std::string_view(value)) {}
    Field(std::string_view key, bool value);
    Field(std::string_view key, double value);

    template <typename Int>
        requires(std::is_integral_v<Int> && !std::is_same_v<Int, bool>)
    Field(std::string_view key, Int value) : key_(key), json_(std::to_string(value)) {}

    const std::string& key() const { return key_; }
    const std::string& json() const { return json_; }

private:
    std::string key_;
    std::string json_;
};

using Fields = std::initializer_list<Field>;

// Sets the service name, the minimum level and where lines go (stdout by default).
void init(std::string service, Level min_level, std::ostream* out = nullptr);
void set_min_level(Level level);

// Pure formatting, used by emit() and by the tests. No key is written twice: a
// reserved or repeated one gets a "_" at the end.
std::string format_line(std::string_view timestamp, Level level, std::string_view service, std::string_view event,
                        Fields fields);

void emit(Level level, std::string_view event, Fields fields = {});

inline void debug(std::string_view event, Fields fields = {}) { emit(Level::debug, event, fields); }
inline void info(std::string_view event, Fields fields = {}) { emit(Level::info, event, fields); }
inline void warn(std::string_view event, Fields fields = {}) { emit(Level::warn, event, fields); }
inline void error(std::string_view event, Fields fields = {}) { emit(Level::error, event, fields); }

}  // namespace tf::log
