#include "game/systems/s02_characters/names.hpp"

#include <algorithm>
#include <optional>

namespace tf::characters {

namespace {

constexpr std::size_t kMinLetters = 2;
constexpr std::size_t kMaxLetters = 12;

// --------------------------------------------------------- UTF-8 ---

std::optional<std::u32string> decode_utf8(std::string_view text) {
    std::u32string out;
    std::size_t i = 0;
    while (i < text.size()) {
        const auto byte = static_cast<unsigned char>(text[i]);
        int extra = 0;
        char32_t cp = 0;
        if (byte < 0x80) {
            cp = byte;
        } else if ((byte & 0xE0) == 0xC0) {
            cp = byte & 0x1F;
            extra = 1;
        } else if ((byte & 0xF0) == 0xE0) {
            cp = byte & 0x0F;
            extra = 2;
        } else if ((byte & 0xF8) == 0xF0) {
            cp = byte & 0x07;
            extra = 3;
        } else {
            return std::nullopt;
        }
        if (extra > 0 && i + static_cast<std::size_t>(extra) >= text.size()) return std::nullopt;  // truncated
        for (int k = 1; k <= extra; ++k) {
            const auto next = static_cast<unsigned char>(text[i + static_cast<std::size_t>(k)]);
            if ((next & 0xC0) != 0x80) return std::nullopt;
            cp = (cp << 6) | (next & 0x3F);
        }
        out.push_back(cp);
        i += 1 + static_cast<std::size_t>(extra);
    }
    return out;
}

std::string encode_utf8(const std::u32string& text) {
    std::string out;
    for (char32_t cp : text) {
        if (cp < 0x80) {
            out.push_back(static_cast<char>(cp));
        } else if (cp < 0x800) {
            out.push_back(static_cast<char>(0xC0 | (cp >> 6)));
            out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
        } else if (cp < 0x10000) {
            out.push_back(static_cast<char>(0xE0 | (cp >> 12)));
            out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
            out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
        } else {
            out.push_back(static_cast<char>(0xF0 | (cp >> 18)));
            out.push_back(static_cast<char>(0x80 | ((cp >> 12) & 0x3F)));
            out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
            out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
        }
    }
    return out;
}

// ------------------------------------------- case and composition ---
// Only the Latin-1 letters the rules allow need care; anything else is
// rejected later as an invalid character.

char32_t to_lower(char32_t c) {
    if (c >= U'A' && c <= U'Z') return c + 32;
    if (c >= 0xC0 && c <= 0xDE && c != 0xD7) return c + 32;  // À-Þ -> à-þ
    return c;
}

char32_t to_upper(char32_t c) {
    if (c >= U'a' && c <= U'z') return c - 32;
    if (c >= 0xE0 && c <= 0xFE && c != 0xF7) return c - 32;
    return c;
}

// NFC for our alphabet: base letter + combining mark -> precomposed letter.
// Returns 0 if the pair does not compose.
char32_t compose(char32_t base, char32_t mark) {
    struct Pair {
        char32_t base, mark, composed;
    };
    static constexpr Pair kPairs[] = {
        {U'a', 0x0301, 0xE1}, {U'e', 0x0301, 0xE9}, {U'i', 0x0301, 0xED}, {U'o', 0x0301, 0xF3}, {U'u', 0x0301, 0xFA},
        {U'a', 0x0300, 0xE0}, {U'e', 0x0300, 0xE8}, {U'i', 0x0300, 0xEC}, {U'o', 0x0300, 0xF2}, {U'u', 0x0300, 0xF9},
        {U'u', 0x0308, 0xFC}, {U'i', 0x0308, 0xEF}, {U'n', 0x0303, 0xF1}, {U'c', 0x0327, 0xE7},
    };
    for (const auto& pair : kPairs) {
        if (pair.base == base && pair.mark == mark) return pair.composed;
    }
    return 0;
}

std::u32string lower_nfc(const std::u32string& text) {
    std::u32string out;
    for (char32_t c : text) {
        c = to_lower(c);
        if (!out.empty()) {
            if (char32_t composed = compose(out.back(), c)) {
                out.back() = composed;
                continue;
            }
        }
        out.push_back(c);
    }
    return out;
}

bool is_allowed_letter(char32_t c) {
    if (c >= U'a' && c <= U'z') return true;
    static constexpr char32_t kExtra[] = {0xF1, 0xE7, 0xE1, 0xE9, 0xED, 0xF3, 0xFA,
                                          0xE0, 0xE8, 0xEC, 0xF2, 0xF9, 0xFC, 0xEF};
    return std::find(std::begin(kExtra), std::end(kExtra), c) != std::end(kExtra);
}

char32_t key_letter(char32_t c) {
    switch (c) {
        case 0xE1: case 0xE0: return U'a';
        case 0xE9: case 0xE8: return U'e';
        case 0xED: case 0xEC: case 0xEF: return U'i';
        case 0xF3: case 0xF2: return U'o';
        case 0xFA: case 0xF9: case 0xFC: return U'u';
        case 0xF1: return U'n';
        case 0xE7: return U'c';
        default: return c;
    }
}

std::u32string key_of(const std::u32string& lower) {
    std::u32string out;
    out.reserve(lower.size());
    for (char32_t c : lower) out.push_back(key_letter(c));
    return out;
}

}  // namespace

std::string name_key(std::string_view utf8) {
    std::u32string decoded;
    if (auto ok = decode_utf8(utf8)) {
        decoded = std::move(*ok);
    } else {
        for (unsigned char c : utf8) {
            if (c < 0x80) decoded.push_back(c);
        }
    }
    return encode_utf8(key_of(lower_nfc(decoded)));
}

NameCheck check_name(std::string_view utf8, const NameFilter& filter) {
    NameCheck check;
    auto decoded = decode_utf8(utf8);
    if (!decoded) {
        check.result = CharCreateResult::CHAR_NAME_INVALID_CHARACTERS;
        return check;
    }
    const std::u32string lower = lower_nfc(*decoded);
    if (lower.size() < kMinLetters || lower.size() > kMaxLetters) {
        check.result = CharCreateResult::CHAR_NAME_INVALID_LENGTH;
        return check;
    }
    if (!std::all_of(lower.begin(), lower.end(), is_allowed_letter)) {
        check.result = CharCreateResult::CHAR_NAME_INVALID_CHARACTERS;
        return check;
    }
    for (std::size_t i = 2; i < lower.size(); ++i) {
        if (lower[i] == lower[i - 1] && lower[i] == lower[i - 2]) {
            check.result = CharCreateResult::CHAR_NAME_THREE_CONSECUTIVE;
            return check;
        }
    }
    check.key = encode_utf8(key_of(lower));
    if (std::find(filter.reserved.begin(), filter.reserved.end(), check.key) != filter.reserved.end()) {
        check.result = CharCreateResult::CHAR_NAME_RESERVED;
        return check;
    }
    for (const auto& word : filter.words) {
        const bool hit = word.contains ? check.key.find(word.key) != std::string::npos : check.key == word.key;
        if (hit) {
            check.result = CharCreateResult::CHAR_NAME_PROFANE;
            return check;
        }
    }
    std::u32string display = lower;
    display[0] = to_upper(display[0]);
    check.display = encode_utf8(display);
    return check;
}

const char* name_reject_reason(CharCreateResult result) {
    switch (result) {
        case CharCreateResult::CHAR_NAME_INVALID_LENGTH: return "length";
        case CharCreateResult::CHAR_NAME_INVALID_CHARACTERS: return "characters";
        case CharCreateResult::CHAR_NAME_THREE_CONSECUTIVE: return "three_consecutive";
        case CharCreateResult::CHAR_NAME_RESERVED: return "reserved";
        case CharCreateResult::CHAR_NAME_PROFANE: return "profane";
        case CharCreateResult::CHAR_CREATE_NAME_IN_USE: return "in_use";
        default: return "other";
    }
}

}  // namespace tf::characters
