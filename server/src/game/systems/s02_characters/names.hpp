// Character name rules (docs/sistemas/02-personajes.md, R8-R12).
//
//   - 2 to 12 letters: a-z, ñ, ç, vowels with acute or grave accent, ü, ï
//     (upper or lower case). No digits, spaces, hyphens or symbols.
//   - Normalized to NFC and stored capitalized: "pEÑA" -> "Peña".
//   - No three equal letters in a row ("Aaron" yes, "Aaaron" no).
//   - The comparison key is lower case without accents (ñ -> n, ç -> c):
//     "Peña", "Pena" and "PÉÑA" share the key "pena", so only one can exist.
//   - The key cannot be a reserved name nor contain a filtered word.
//
// Pure functions: no database, no world. Uniqueness is checked by 02 against
// the unique index on characters.name_key.
#pragma once

#include "common/opcodes.hpp"

#include <string>
#include <string_view>
#include <vector>

namespace tf::characters {

struct NameFilter {
    struct Word {
        std::string key;      // already a name key
        bool contains = true;  // false = the whole key must match
    };
    std::vector<std::string> reserved;  // name keys
    std::vector<Word> words;
};

struct NameCheck {
    CharCreateResult result = CharCreateResult::CHAR_CREATE_SUCCESS;
    std::string display;  // "Peña" (only when result is success)
    std::string key;      // "pena"
};

// Applies R8-R12 (everything except uniqueness).
NameCheck check_name(std::string_view utf8, const NameFilter& filter);

// Comparison key of any text (R11). Invalid UTF-8 bytes are dropped.
std::string name_key(std::string_view utf8);

// Reason label for logs and metrics (character.name_rejected).
const char* name_reject_reason(CharCreateResult result);

}  // namespace tf::characters
