#include "game/systems/s18_breaches/chronicle.hpp"

#include "game/systems/s18_breaches/rng.hpp"

#include <algorithm>
#include <cstdlib>

namespace tf::breaches {

namespace {

const std::string& faction_name(const ChronicleData& data, Faction f) {
    return f == Faction::seal ? data.seal_name : data.veil_name;
}

Faction other(Faction f) { return f == Faction::seal ? Faction::veil : Faction::seal; }

// Sentences start with "la Brecha…" or "el Sello…": capitalise the first ASCII letter.
std::string sentence(std::string text) {
    if (!text.empty() && text[0] >= 'a' && text[0] <= 'z') text[0] = static_cast<char>(text[0] - 'a' + 'A');
    return text;
}

}  // namespace

std::string fill_template(std::string text, const std::map<std::string, std::string>& values) {
    for (const auto& [key, value] : values) {
        const std::string token = "{" + key + "}";
        for (auto pos = text.find(token); pos != std::string::npos; pos = text.find(token, pos + value.size())) {
            text.replace(pos, token.size(), value);
        }
    }
    return text;
}

std::string pick_phrase(const ChronicleData& data, const std::string& situation, Faction side, std::uint64_t& state) {
    std::vector<const ChroniclePhrase*> options;
    std::uint32_t total = 0;
    for (const auto& p : data.phrases) {
        if (p.situation == situation && (p.side == Faction::none || p.side == side) && p.weight > 0) {
            options.push_back(&p);
            total += p.weight;
        }
    }
    if (options.empty()) return {};
    state = splitmix64(state);
    std::uint32_t roll = static_cast<std::uint32_t>(state % total);
    for (const auto* p : options) {
        if (roll < p->weight) return p->text;
        roll -= p->weight;
    }
    return options.back()->text;
}

std::string write_chronicle(const ChronicleData& data, const BattleOutput& battle, const ChronicleInput& input) {
    std::uint64_t state = input.seed;
    std::vector<std::string> lines;
    auto name_of = [&](std::uint32_t id) {
        auto it = input.names.find(id);
        return it == input.names.end() ? std::string("una Brecha sin nombre") : it->second;
    };
    auto add = [&](const std::string& situation, Faction side, std::map<std::string, std::string> values) {
        const std::string phrase = pick_phrase(data, situation, side, state);
        if (!phrase.empty()) lines.push_back(sentence(fill_template(phrase, values)));
    };

    add("intro", Faction::none, {{"hora", input.bell_hhmm}});

    // Turnout per faction: attackers belong to the enemy of the old owner.
    std::uint32_t seal = 0, veil = 0;
    for (const auto& b : battle.brechas) {
        const std::uint32_t defenders_seal = b.old_owner == Faction::seal ? b.defenders : b.attackers;
        seal += defenders_seal;
        veil += b.attackers + b.defenders - defenders_seal;
    }

    const BrechaOutcome* closest = nullptr;
    const BrechaOutcome* best_defended = nullptr;
    std::int64_t closest_margin = 0, best_margin = 0;
    bool any_attack = false;
    for (const auto& b : battle.brechas) {
        if (b.attackers == 0) continue;
        any_attack = true;
        if (b.flipped) {
            add("flip", b.new_owner, {{"brecha", name_of(b.brecha_id)}, {"ganador", faction_name(data, b.new_owner)},
                                      {"perdedor", faction_name(data, b.old_owner)}});
        }
        const std::int64_t total = std::max<std::int64_t>(1, b.attack_final + b.defense_final);
        const std::int64_t margin = std::llabs(b.attack_final - b.defense_final) * 1000 / total;
        if (!closest || margin < closest_margin) {
            closest = &b;
            closest_margin = margin;
        }
        const std::int64_t held_by = b.defense_final - b.attack_final;
        if (!b.flipped && (!best_defended || held_by > best_margin)) {
            best_defended = &b;
            best_margin = held_by;
        }
    }
    if (!any_attack) {
        add("no_attack", Faction::none, {});
    } else {
        if (best_defended) {
            add("hold", best_defended->old_owner,
                {{"brecha", name_of(best_defended->brecha_id)}, {"ganador", faction_name(data, best_defended->old_owner)},
                 {"perdedor", faction_name(data, other(best_defended->old_owner))}});
        }
        if (closest && closest != best_defended) add("close_call", Faction::none, {{"brecha", name_of(closest->brecha_id)}});
    }
    add("turnout", Faction::none, {{"sello", std::to_string(seal)}, {"velo", std::to_string(veil)}});

    if (!input.opted_in_names.empty()) {
        std::string list;
        for (std::size_t i = 0; i < input.opted_in_names.size(); ++i) {
            if (i > 0) list += i + 1 == input.opted_in_names.size() ? " y " : ", ";
            list += input.opted_in_names[i];
        }
        add("names", Faction::none, {{"nombres", list}});
    }

    std::string text;
    for (const auto& line : lines) {
        if (!text.empty()) text += ' ';
        text += line;
    }
    return text;
}

}  // namespace tf::breaches
