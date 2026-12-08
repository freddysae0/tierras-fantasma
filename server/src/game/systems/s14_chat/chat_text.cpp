#include "game/systems/s14_chat/chat_text.hpp"

namespace tf::s14 {

namespace {

// Decodes one code point at `i`; advances `i`. nullopt on invalid UTF-8
// (overlong forms, surrogates and values above U+10FFFF included).
std::optional<char32_t> decode(std::string_view s, std::size_t& i) {
    const auto byte = [&](std::size_t k) { return static_cast<unsigned char>(s[k]); };
    const unsigned char b0 = byte(i);
    if (b0 < 0x80) {
        ++i;
        return b0;
    }
    std::size_t extra = 0;
    char32_t cp = 0;
    char32_t min = 0;
    if ((b0 & 0xE0) == 0xC0) { extra = 1; cp = b0 & 0x1F; min = 0x80; }
    else if ((b0 & 0xF0) == 0xE0) { extra = 2; cp = b0 & 0x0F; min = 0x800; }
    else if ((b0 & 0xF8) == 0xF0) { extra = 3; cp = b0 & 0x07; min = 0x10000; }
    else return std::nullopt;
    if (i + extra >= s.size()) return std::nullopt;  // truncated sequence
    for (std::size_t k = 1; k <= extra; ++k) {
        const unsigned char b = byte(i + k);
        if ((b & 0xC0) != 0x80) return std::nullopt;
        cp = (cp << 6) | (b & 0x3F);
    }
    if (cp < min || cp > 0x10FFFF || (cp >= 0xD800 && cp <= 0xDFFF)) return std::nullopt;
    i += extra + 1;
    return cp;
}

void encode(char32_t cp, std::string& out) {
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

// R3: control characters, bidirectional controls and invisible characters.
bool is_forbidden(char32_t cp) {
    if (cp < 0x20 || (cp >= 0x7F && cp <= 0x9F)) return true;               // C0, DEL, C1
    if (cp == 0x00AD || cp == 0x061C || cp == 0x180E || cp == 0xFEFF) return true;  // soft hyphen, ALM, MVS, BOM
    if (cp >= 0x200B && cp <= 0x200F) return true;                          // zero width, LRM, RLM
    if (cp >= 0x202A && cp <= 0x202E) return true;                          // bidi embeddings and overrides
    if (cp >= 0x2060 && cp <= 0x2069) return true;                          // word joiner, invisible ops, isolates
    if (cp >= 0xFFF9 && cp <= 0xFFFB) return true;                          // interlinear annotations
    if (cp >= 0xE0000 && cp <= 0xE007F) return true;                        // tag characters
    return false;
}

// Latin letters with accents -> base letter (enough for Spanish and its neighbours).
char32_t strip_accent(char32_t cp) {
    if (cp >= 0xC0 && cp <= 0xFF) {
        static constexpr char kMap[] =
            "aaaaaaaceeeeiiii"   // C0-CF
            "dnooooo*ouuuuyts"   // D0-DF (D7 = x sign)
            "aaaaaaaceeeeiiii"   // E0-EF
            "dnooooo/ouuuuyty";  // F0-FF (F7 = division sign)
        const char mapped = kMap[cp - 0xC0];
        return (mapped == '*' || mapped == '/') ? cp : static_cast<char32_t>(mapped);
    }
    return cp;
}

}  // namespace

std::optional<CleanText> clean_text(std::string_view raw) {
    CleanText out;
    out.text.reserve(raw.size());
    std::size_t i = 0;
    while (i < raw.size()) {
        const auto cp = decode(raw, i);
        if (!cp) return std::nullopt;
        if (is_forbidden(*cp)) continue;
        encode(*cp, out.text);
    }
    // Trim spaces at both ends.
    const auto first = out.text.find_first_not_of(' ');
    if (first == std::string::npos) {
        out.text.clear();
    } else {
        const auto last = out.text.find_last_not_of(' ');
        out.text = out.text.substr(first, last - first + 1);
    }
    out.code_points = code_point_count(out.text);
    return out;
}

std::vector<std::string_view> split_words(std::string_view text) {
    std::vector<std::string_view> words;
    std::size_t start = 0;
    while (start < text.size()) {
        const auto space = text.find(' ', start);
        const auto end = space == std::string_view::npos ? text.size() : space;
        if (end > start) words.push_back(text.substr(start, end - start));
        start = end + 1;
    }
    return words;
}

std::string fold_word(std::string_view word) {
    std::string out;
    std::size_t i = 0;
    while (i < word.size()) {
        const auto decoded = decode(word, i);
        if (!decoded) {
            ++i;
            continue;
        }
        char32_t cp = strip_accent(*decoded);
        if (cp >= 'A' && cp <= 'Z') cp = cp - 'A' + 'a';
        switch (cp) {  // look-alike characters (R18)
            case '0': cp = 'o'; break;
            case '1': cp = 'i'; break;
            case '3': cp = 'e'; break;
            case '4': cp = 'a'; break;
            case '@': cp = 'a'; break;
            case '$': cp = 's'; break;
            default: break;
        }
        const bool keep = (cp >= 'a' && cp <= 'z') || (cp >= '0' && cp <= '9');
        if (!keep) continue;  // separators between letters disappear
        const char c = static_cast<char>(cp);
        if (!out.empty() && out.back() == c) continue;  // repeated letters reduced
        out.push_back(c);
    }
    return out;
}

std::size_t code_point_count(std::string_view text) {
    std::size_t count = 0;
    for (const char c : text) {
        if ((static_cast<unsigned char>(c) & 0xC0) != 0x80) ++count;
    }
    return count;
}

std::uint32_t fnv1a(std::string_view text, std::uint32_t seed) {
    std::uint32_t hash = seed;
    for (const char c : text) {
        hash ^= static_cast<unsigned char>(c);
        hash *= 16777619u;
    }
    return hash;
}

}  // namespace tf::s14
