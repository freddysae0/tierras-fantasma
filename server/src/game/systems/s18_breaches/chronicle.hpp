// The chronicle of a battle, v0.1: Spanish sentence templates from
// chronicle.json filled with the battle data (R31). Which template is used is
// decided by the battle seed, so the same battle always reads the same.
// No character names unless they opted in (R32): the caller passes only those.
#pragma once

#include "game/systems/s18_breaches/content.hpp"
#include "game/systems/s18_breaches/formula.hpp"

#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace tf::breaches {

constexpr std::uint16_t kChronicleTemplateVersion = 1;

struct ChronicleInput {
    std::string bell_hhmm;                         // local time of the bell
    std::map<std::uint32_t, std::string> names;    // brecha_id -> "la Brecha de…"
    std::vector<std::string> opted_in_names;       // characters that allowed it (R32)
    std::uint64_t seed = 0;
};

std::string write_chronicle(const ChronicleData& data, const BattleOutput& battle, const ChronicleInput& input);

// Replaces every {key} of a template with its value.
std::string fill_template(std::string text, const std::map<std::string, std::string>& values);

// A random template of a situation (and side), weighted. Empty if none.
std::string pick_phrase(const ChronicleData& data, const std::string& situation, Faction side, std::uint64_t& state);

}  // namespace tf::breaches
