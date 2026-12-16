#include "common/log.hpp"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <ctime>
#include <iostream>
#include <mutex>
#include <vector>

namespace tf::log {

namespace {

struct LoggerState {
    std::mutex mutex;
    std::string service = "server";
    Level min_level = Level::info;
    std::ostream* out = &std::cout;
};

LoggerState& state() {
    static LoggerState s;
    return s;
}

std::string utc_timestamp_now() {
    using namespace std::chrono;
    const auto now = system_clock::now();
    const auto ms = duration_cast<milliseconds>(now.time_since_epoch()) % 1000;
    const std::time_t seconds = system_clock::to_time_t(now);
    std::tm utc{};
#if defined(_WIN32)
    gmtime_s(&utc, &seconds);
#else
    gmtime_r(&seconds, &utc);
#endif
    char buffer[32];
    std::snprintf(buffer, sizeof(buffer), "%04d-%02d-%02dT%02d:%02d:%02d.%03dZ", utc.tm_year + 1900, utc.tm_mon + 1,
                  utc.tm_mday, utc.tm_hour, utc.tm_min, utc.tm_sec, static_cast<int>(ms.count()));
    return buffer;
}

}  // namespace

std::optional<Level> parse_level(std::string_view name) {
    if (name == "debug") return Level::debug;
    if (name == "info") return Level::info;
    if (name == "warn") return Level::warn;
    if (name == "error") return Level::error;
    return std::nullopt;
}

const char* level_name(Level level) {
    switch (level) {
        case Level::debug: return "debug";
        case Level::info: return "info";
        case Level::warn: return "warn";
        case Level::error: return "error";
    }
    return "info";
}

std::string json_escape(std::string_view text) {
    std::string out;
    out.reserve(text.size());
    for (const char c : text) {
        switch (c) {
            case '"': out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            default:
                if (static_cast<unsigned char>(c) < 0x20) {
                    char buffer[8];
                    std::snprintf(buffer, sizeof(buffer), "\\u%04x", static_cast<unsigned>(static_cast<unsigned char>(c)));
                    out += buffer;
                } else {
                    out += c;
                }
        }
    }
    return out;
}

Field::Field(std::string_view key, std::string_view value) : key_(key), json_("\"" + json_escape(value) + "\"") {}

Field::Field(std::string_view key, bool value) : key_(key), json_(value ? "true" : "false") {}

Field::Field(std::string_view key, double value) : key_(key) {
    char buffer[32];
    std::snprintf(buffer, sizeof(buffer), "%.6g", value);
    json_ = buffer;
}

void init(std::string service, Level min_level, std::ostream* out) {
    auto& s = state();
    std::lock_guard lock(s.mutex);
    s.service = std::move(service);
    s.min_level = min_level;
    s.out = out ? out : &std::cout;
}

void set_min_level(Level level) {
    auto& s = state();
    std::lock_guard lock(s.mutex);
    s.min_level = level;
}

std::string format_line(std::string_view timestamp, Level level, std::string_view service, std::string_view event,
                        Fields fields) {
    std::string line;
    line.reserve(128);
    line += "{\"ts\":\"";
    line += json_escape(timestamp);
    line += "\",\"level\":\"";
    line += level_name(level);
    line += "\",\"service\":\"";
    line += json_escape(service);
    line += "\",\"event\":\"";
    line += json_escape(event);
    line += "\"";
    std::vector<std::string> used{"ts", "level", "service", "event"};
    for (const auto& field : fields) {
        std::string key = field.key();
        while (std::find(used.begin(), used.end(), key) != used.end()) key += '_';
        used.push_back(key);
        line += ",\"";
        line += json_escape(key);
        line += "\":";
        line += field.json();
    }
    line += "}";
    return line;
}

void emit(Level level, std::string_view event, Fields fields) {
    auto& s = state();
    std::lock_guard lock(s.mutex);
    if (level < s.min_level) return;
    *s.out << format_line(utc_timestamp_now(), level, s.service, event, fields) << '\n';
    s.out->flush();
}

}  // namespace tf::log
