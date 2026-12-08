#include "game/systems/s14_chat/chat_language.hpp"

#include "game/systems/s14_chat/chat_text.hpp"

#include <iterator>

namespace tf::s14 {

void LanguageTable::add_word(Faction faction, std::uint8_t syllables, std::string word) {
    words_[faction][syllables].push_back(std::move(word));
}

bool LanguageTable::has_language(Faction faction) const { return words_.contains(faction); }

std::string LanguageTable::garble(Faction speaker, std::string_view text) const {
    const auto language = words_.find(speaker);
    if (language == words_.end() || language->second.empty()) return {};
    const auto& by_syllables = language->second;
    const std::uint8_t max_syllables = by_syllables.rbegin()->first;
    // The faction is part of the seed: the same word sounds different in each language.
    const auto seed = fnv1a(std::to_string(static_cast<int>(speaker)));

    std::string out;
    for (const auto word : split_words(text)) {
        const std::string folded = fold_word(word);
        // About one syllable every three letters, within the lists available.
        auto syllables = static_cast<std::uint8_t>(folded.size() / 3 + 1);
        if (syllables > max_syllables) syllables = max_syllables;
        auto list = by_syllables.lower_bound(syllables);
        if (list == by_syllables.end()) list = std::prev(by_syllables.end());
        const auto& candidates = list->second;
        std::string replacement = candidates[fnv1a(folded, seed) % candidates.size()];

        // Keep the shape: capital letter and final punctuation of the original.
        if (!word.empty() && word.front() >= 'A' && word.front() <= 'Z' && !replacement.empty() &&
            replacement.front() >= 'a' && replacement.front() <= 'z') {
            replacement.front() = static_cast<char>(replacement.front() - 'a' + 'A');
        }
        if (!word.empty() && std::string_view(".,!?;:").find(word.back()) != std::string_view::npos) {
            replacement.push_back(word.back());
        }
        if (!out.empty()) out.push_back(' ');
        out += replacement;
    }
    return out;
}

}  // namespace tf::s14
