// Small text helpers of system 19: splitting command lines, counting UTF-8
// characters and cleaning control characters from ticket texts (R20).
#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace tf::moderation {

inline std::string_view trim(std::string_view s) {
    while (!s.empty() && (s.front() == ' ' || s.front() == '\t')) s.remove_prefix(1);
    while (!s.empty() && (s.back() == ' ' || s.back() == '\t' || s.back() == '\r' || s.back() == '\n')) s.remove_suffix(1);
    return s;
}

inline std::vector<std::string> split_words(std::string_view s) {
    std::vector<std::string> words;
    std::string current;
    for (char c : s) {
        if (c == ' ' || c == '\t') {
            if (!current.empty()) words.push_back(std::move(current));
            current.clear();
        } else {
            current += c;
        }
    }
    if (!current.empty()) words.push_back(std::move(current));
    return words;
}

// Characters, not bytes: "á" counts as one.
inline std::size_t utf8_length(std::string_view s) {
    std::size_t n = 0;
    for (unsigned char c : s) {
        if ((c & 0xC0) != 0x80) ++n;
    }
    return n;
}

// Removes ASCII control characters (newlines included) and trims.
inline std::string clean_text(std::string_view s) {
    std::string out;
    out.reserve(s.size());
    for (unsigned char c : s) {
        if (c >= 0x20 && c != 0x7F) out += static_cast<char>(c);
    }
    return std::string(trim(out));
}

// "3d", "12h", "90m"; a bare number means hours. nullopt if invalid.
inline std::optional<std::int64_t> parse_duration_seconds(std::string_view s) {
    if (s.empty()) return std::nullopt;
    std::int64_t unit = 3600;
    const char last = s.back();
    if (last == 'd' || last == 'h' || last == 'm') {
        unit = last == 'd' ? 86400 : last == 'h' ? 3600 : 60;
        s.remove_suffix(1);
    }
    if (s.empty() || s.size() > 6) return std::nullopt;
    std::int64_t value = 0;
    for (char c : s) {
        if (c < '0' || c > '9') return std::nullopt;
        value = value * 10 + (c - '0');
    }
    return value * unit;
}

inline std::optional<std::int64_t> parse_number(std::string_view s, std::int64_t min, std::int64_t max) {
    if (s.empty() || s.size() > 12) return std::nullopt;
    std::int64_t value = 0;
    for (char c : s) {
        if (c < '0' || c > '9') return std::nullopt;
        value = value * 10 + (c - '0');
    }
    if (value < min || value > max) return std::nullopt;
    return value;
}

inline std::optional<float> parse_float(std::string_view s) {
    try {
        std::size_t used = 0;
        const float value = std::stof(std::string(s), &used);
        if (used != s.size()) return std::nullopt;
        return value;
    } catch (...) {
        return std::nullopt;
    }
}

}  // namespace tf::moderation
