#include "game/systems/s15_social/names.hpp"

#include <cstdint>

namespace tf::s15 {

namespace {

// Base letter of each Latin-1 code point U+00C0..U+00FF, lower case
// ('*' = not a letter: U+00D7 multiplication and U+00F7 division signs).
constexpr std::string_view kLatin1Base =
    "aaaaaaaceeeeiiiidnooooo*ouuuuyts"   // U+00C0..U+00DF (Þ -> t, ß -> s)
    "aaaaaaaceeeeiiiidnooooo*ouuuuyty";  // U+00E0..U+00FF

// Decodes the Latin-1 letter at text[i] (two UTF-8 bytes C3 xx). 0 if it is not one.
char latin1_base(std::string_view text, std::size_t i) {
    if (i + 1 >= text.size() || static_cast<unsigned char>(text[i]) != 0xC3) return 0;
    const auto second = static_cast<unsigned char>(text[i + 1]);
    if (second < 0x80 || second > 0xBF) return 0;
    const char base = kLatin1Base[second - 0x80];  // C3 80 = U+00C0
    return base == '*' ? 0 : base;
}

bool is_ascii_letter(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); }

}  // namespace

std::size_t utf8_length(std::string_view text) {
    std::size_t count = 0;
    for (unsigned char c : text) {
        if ((c & 0xC0) != 0x80) ++count;  // every byte that does not continue a sequence
    }
    return count;
}

bool is_valid_guild_name(std::string_view name) {
    const auto length = utf8_length(name);
    if (length < 3 || length > 24) return false;
    if (name.front() == ' ' || name.back() == ' ') return false;
    for (std::size_t i = 0; i < name.size(); ++i) {
        const char c = name[i];
        if (is_ascii_letter(c) || c == '\'') continue;
        if (c == ' ') {
            if (name[i + 1] == ' ') return false;  // never the last char (checked above)
            continue;
        }
        if (latin1_base(name, i) != 0) {
            ++i;  // two bytes
            continue;
        }
        return false;
    }
    return true;
}

std::string guild_name_key(std::string_view name) {
    std::string key;
    key.reserve(name.size());
    for (std::size_t i = 0; i < name.size(); ++i) {
        const char c = name[i];
        if (c >= 'A' && c <= 'Z') {
            key.push_back(static_cast<char>(c - 'A' + 'a'));
        } else if (const char base = latin1_base(name, i); base != 0) {
            key.push_back(base);
            ++i;
        } else {
            key.push_back(c);
        }
    }
    return key;
}

}  // namespace tf::s15
