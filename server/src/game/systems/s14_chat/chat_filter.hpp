// Server-side chat filter (docs/sistemas/14-chat.md, R18-R22).
//
// Rules live in data (server/data/s14_chat/filter_rules.json, the
// `chat_filter_rule` table of the spec):
//   word       -> the folded word equals the pattern ("m4l0" == "malo");
//   substring  -> the pattern appears inside a folded word or inside the
//                 whole message with the separators removed;
//   detector   -> a detector written in code: email, phone, url, handle.
// No regular expressions in data: they could hang the server.
// Action `block` drops the whole message; `mask` replaces the word by
// asterisks of the same length.
#pragma once

#include <nlohmann/json.hpp>

#include <cstdint>
#include <set>
#include <string>
#include <string_view>
#include <vector>

namespace tf::s14 {

enum class FilterAction : std::uint8_t { mask, block };
enum class MatchMode : std::uint8_t { word, substring, detector };
enum class FilterResult : std::uint8_t { clean = 0, masked = 1, blocked = 2 };

const char* filter_result_name(FilterResult result);

struct FilterRule {
    std::uint32_t id = 0;
    std::string pattern;  // folded at load time (or the detector name)
    MatchMode mode = MatchMode::word;
    FilterAction action = FilterAction::mask;
    std::string category;
};

struct FilterOutcome {
    FilterResult result = FilterResult::clean;
    std::string text;  // what is delivered (empty when blocked)
};

class ChatFilter {
public:
    // Adds a rule; returns false if the mode, action or detector is unknown.
    bool add_rule(std::uint32_t id, std::string_view pattern, std::string_view mode, std::string_view action,
                  std::string category);
    // Words that never match a substring rule (generated place names...).
    void add_allowed(std::string_view word);
    // Top-level domains the url detector recognises in "name.tld".
    void add_tld(std::string_view tld);

    FilterOutcome apply(std::string_view clean_text) const;
    std::size_t rule_count() const { return rules_.size(); }

private:
    bool detector_matches(std::string_view name, std::string_view lowered) const;
    bool looks_like_domain(std::string_view word) const;

    std::vector<FilterRule> rules_;
    std::set<std::string> allowed_;
    std::set<std::string> tlds_;
};

}  // namespace tf::s14
