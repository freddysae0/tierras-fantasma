// Language between factions (docs/sistemas/14-chat.md, decision 3 and
// R7-R8; pending decision B9 resolved "as WoW").
//
// The other faction does not understand say, yell or free emotes. Each word
// is replaced by a word of the speaker's faction language (data:
// server/data/s14_chat/language_words.json), chosen by a hash of the folded
// word: the same word always sounds the same, and the number of words is
// kept. The original text never reaches the other faction.
#pragma once

#include "game/core/entity.hpp"

#include <cstdint>
#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace tf::s14 {

class LanguageTable {
public:
    void add_word(Faction faction, std::uint8_t syllables, std::string word);
    bool has_language(Faction faction) const;

    // Deterministic conversion of `text` to `speaker`'s language.
    std::string garble(Faction speaker, std::string_view text) const;

private:
    // faction -> syllable count -> words
    std::map<Faction, std::map<std::uint8_t, std::vector<std::string>>> words_;
};

}  // namespace tf::s14
