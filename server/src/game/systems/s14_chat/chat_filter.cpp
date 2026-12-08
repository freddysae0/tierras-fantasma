#include "game/systems/s14_chat/chat_filter.hpp"

#include "game/systems/s14_chat/chat_text.hpp"

#include <algorithm>

namespace tf::s14 {

namespace {

bool is_alnum(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9'); }
bool is_digit(char c) { return c >= '0' && c <= '9'; }

std::string ascii_lower(std::string_view text) {
    std::string out(text);
    for (char& c : out) {
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
    }
    return out;
}

// R22: 7 or more digits even with spaces, dashes, dots or brackets between them.
bool has_phone_number(std::string_view lowered) {
    int digits = 0;
    for (const char c : lowered) {
        if (is_digit(c)) {
            if (++digits >= 7) return true;
        } else if (c != ' ' && c != '-' && c != '.' && c != '(' && c != ')' && c != '+' && c != '/') {
            digits = 0;
        }
    }
    return false;
}

// name@domain.tld
bool has_email(std::string_view lowered) {
    for (std::size_t at = lowered.find('@'); at != std::string_view::npos; at = lowered.find('@', at + 1)) {
        if (at == 0 || !is_alnum(lowered[at - 1])) continue;
        std::size_t i = at + 1;
        while (i < lowered.size() && (is_alnum(lowered[i]) || lowered[i] == '-')) ++i;
        if (i == at + 1 || i + 1 >= lowered.size() || lowered[i] != '.') continue;
        if (is_alnum(lowered[i + 1])) return true;
    }
    return false;
}

// @name (social network user)
bool has_handle(const std::vector<std::string_view>& words) {
    return std::any_of(words.begin(), words.end(), [](std::string_view w) {
        return w.size() > 1 && w[0] == '@' && (is_alnum(w[1]) || w[1] == '_');
    });
}

}  // namespace

const char* filter_result_name(FilterResult result) {
    switch (result) {
        case FilterResult::clean: return "clean";
        case FilterResult::masked: return "masked";
        case FilterResult::blocked: return "blocked";
    }
    return "clean";
}

bool ChatFilter::add_rule(std::uint32_t id, std::string_view pattern, std::string_view mode, std::string_view action,
                          std::string category) {
    FilterRule rule;
    rule.id = id;
    rule.category = std::move(category);
    if (action == "mask") rule.action = FilterAction::mask;
    else if (action == "block") rule.action = FilterAction::block;
    else return false;

    if (mode == "word" || mode == "substring") {
        rule.mode = mode == "word" ? MatchMode::word : MatchMode::substring;
        rule.pattern = fold_word(pattern);
        if (rule.pattern.empty()) return false;
    } else if (mode == "detector") {
        rule.mode = MatchMode::detector;
        rule.pattern = std::string(pattern);
        const bool known = rule.pattern == "email" || rule.pattern == "phone" || rule.pattern == "url" ||
                           rule.pattern == "handle";
        // A detector finds data, not a word: it can only block.
        if (!known || rule.action != FilterAction::block) return false;
    } else {
        return false;
    }
    rules_.push_back(std::move(rule));
    return true;
}

void ChatFilter::add_allowed(std::string_view word) { allowed_.insert(fold_word(word)); }

void ChatFilter::add_tld(std::string_view tld) { tlds_.insert(ascii_lower(tld)); }

bool ChatFilter::looks_like_domain(std::string_view word) const {
    while (!word.empty() && std::string_view(".,;:!?)\"'").find(word.back()) != std::string_view::npos) {
        word.remove_suffix(1);
    }
    std::size_t labels = 0;
    std::string_view last;
    std::size_t start = 0;
    while (start <= word.size()) {
        const auto dot = word.find('.', start);
        const auto end = dot == std::string_view::npos ? word.size() : dot;
        const auto label = word.substr(start, end - start);
        if (label.empty()) return false;
        for (const char c : label) {
            if (!is_alnum(c) && c != '-') return false;
        }
        ++labels;
        last = label;
        if (dot == std::string_view::npos) break;
        start = dot + 1;
    }
    return labels >= 2 && tlds_.contains(std::string(last));
}

bool ChatFilter::detector_matches(std::string_view name, std::string_view lowered) const {
    const auto words = split_words(lowered);
    if (name == "phone") return has_phone_number(lowered);
    if (name == "handle") return has_handle(words);
    if (name == "email") {
        if (has_email(lowered)) return true;
        // "pepe arroba correo punto com": the at sign written as a word.
        return std::any_of(words.begin(), words.end(), [](std::string_view w) { return fold_word(w) == "aroba"; });
    }
    if (name == "url") {
        if (lowered.find("http://") != std::string_view::npos || lowered.find("https://") != std::string_view::npos ||
            lowered.find("www.") != std::string_view::npos) {
            return true;
        }
        for (std::size_t i = 0; i < words.size(); ++i) {
            if (looks_like_domain(words[i])) return true;
            // "web punto com": the dot written as a word.
            if (i + 1 < words.size() && fold_word(words[i]) == "punto" && tlds_.contains(fold_word(words[i + 1]))) {
                return true;
            }
        }
    }
    return false;
}

FilterOutcome ChatFilter::apply(std::string_view clean_text) const {
    const auto words = split_words(clean_text);
    std::vector<std::string> folded;
    folded.reserve(words.size());
    for (const auto word : words) folded.push_back(fold_word(word));

    // Candidates: every word, plus runs of one-letter words ("m a l o").
    struct Candidate {
        std::string folded;
        std::vector<std::size_t> words;
    };
    std::vector<Candidate> candidates;
    for (std::size_t i = 0; i < words.size(); ++i) candidates.push_back({folded[i], {i}});
    for (std::size_t i = 0; i < words.size();) {
        if (folded[i].size() != 1) {
            ++i;
            continue;
        }
        Candidate run;
        while (i < words.size() && folded[i].size() == 1) {
            run.folded += folded[i];
            run.words.push_back(i);
            ++i;
        }
        if (run.words.size() > 1) {
            run.folded = fold_word(run.folded);  // "m a a l o" -> "malo"
            candidates.push_back(std::move(run));
        }
    }
    std::string joined;
    for (const auto& f : folded) joined += f;
    joined = fold_word(joined);
    const std::string lowered = ascii_lower(clean_text);

    bool blocked = false;
    std::vector<bool> masked(words.size(), false);
    const auto hit = [&](const FilterRule& rule, const std::vector<std::size_t>& indices) {
        if (rule.action == FilterAction::block) {
            blocked = true;
        } else {
            for (const auto i : indices) masked[i] = true;
        }
    };

    for (const auto& rule : rules_) {
        if (blocked) break;
        switch (rule.mode) {
            case MatchMode::detector:
                if (detector_matches(rule.pattern, lowered)) blocked = true;
                break;
            case MatchMode::word:
                for (const auto& c : candidates) {
                    if (c.folded == rule.pattern) hit(rule, c.words);
                }
                break;
            case MatchMode::substring:
                for (const auto& c : candidates) {
                    if (!allowed_.contains(c.folded) && c.folded.find(rule.pattern) != std::string::npos) hit(rule, c.words);
                }
                // Across words ("te voy a matar"): only blocking rules, there is no single word to mask.
                if (rule.action == FilterAction::block && !allowed_.contains(joined) &&
                    joined.find(rule.pattern) != std::string::npos) {
                    blocked = true;
                }
                break;
        }
    }

    if (blocked) return {FilterResult::blocked, {}};
    if (std::none_of(masked.begin(), masked.end(), [](bool m) { return m; })) {
        return {FilterResult::clean, std::string(clean_text)};
    }
    // Rebuild keeping the original spacing; masked words become asterisks.
    std::string out;
    std::size_t cursor = 0;
    for (std::size_t i = 0; i < words.size(); ++i) {
        const auto offset = static_cast<std::size_t>(words[i].data() - clean_text.data());
        out.append(clean_text.substr(cursor, offset - cursor));
        if (masked[i]) out.append(code_point_count(words[i]), '*');
        else out.append(words[i]);
        cursor = offset + words[i].size();
    }
    out.append(clean_text.substr(cursor));
    return {FilterResult::masked, out};
}

}  // namespace tf::s14
