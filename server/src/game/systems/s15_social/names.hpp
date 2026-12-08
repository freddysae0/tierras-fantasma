// Text rules of system 15: UTF-8 lengths and guild names (R29).
#pragma once

#include <cstddef>
#include <string>
#include <string_view>

namespace tf::s15 {

// Number of characters (code points) of a UTF-8 string; invalid bytes count as one each.
std::size_t utf8_length(std::string_view text);

// R29: 3 to 24 characters, only letters (a-z and the Latin-1 letters: á, ñ,
// ü...), single spaces between words and the apostrophe.
bool is_valid_guild_name(std::string_view name);

// Comparison key: lower case and without accents ("Órden del Alba" and
// "orden del alba" collide). Used for the unique index of guild names.
std::string guild_name_key(std::string_view name);

}  // namespace tf::s15
