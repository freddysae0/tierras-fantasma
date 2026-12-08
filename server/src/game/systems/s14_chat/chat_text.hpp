// Text helpers of the chat (docs/sistemas/14-chat.md, R2-R3 and R18).
//
// The chat works on UTF-8 text from an untrusted client:
//   clean_text()  -> drops control, bidirectional and invisible characters (R3)
//                    and rejects invalid UTF-8;
//   fold_word()   -> the "normalized form" the filter and the language
//                    conversion compare: lower case, no accents, look-alike
//                    digits and symbols replaced, separators removed and
//                    repeated letters reduced (R18).
// Nothing here ever logs the text.
#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace tf::s14 {

struct CleanText {
    std::string text;              // UTF-8, trimmed, without forbidden characters
    std::size_t code_points = 0;   // length the limit of R2 counts
};

// nullopt if `raw` is not valid UTF-8 (the message is dropped).
std::optional<CleanText> clean_text(std::string_view raw);

// Splits on spaces (the text is already clean: no tabs or new lines).
std::vector<std::string_view> split_words(std::string_view text);

// Normalized form of one word for comparisons (R18). "M4l0", "m.a.l.o" and
// "maaaalo" all fold to "malo". Only ASCII letters and digits remain.
std::string fold_word(std::string_view word);

// Number of code points of valid UTF-8 text.
std::size_t code_point_count(std::string_view text);

// 32-bit FNV-1a: small, stable across platforms and runs (deterministic
// language conversion, duplicate detection without keeping the text).
std::uint32_t fnv1a(std::string_view text, std::uint32_t seed = 2166136261u);

}  // namespace tf::s14
