// Read-only content of system 02 (docs/sistemas/02-personajes.md, "Datos"):
//   - races, classes and allowed race-class pairs: shared/data/characters.json
//     (the same file the Godot client reads; tables race_template,
//     class_template and race_class_allowed of the spec);
//   - start position per race: server/data/s02_characters/start_positions.json
//     (player_create_info);
//   - reserved names and filtered words: server/data/s02_characters/names.json.
#pragma once

#include "game/core/entity.hpp"
#include "game/systems/s02_characters/names.hpp"

#include <nlohmann/json.hpp>

#include <array>
#include <cstdint>
#include <set>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace tf::characters {

// LPC appearance slots, in the order of CMSG_CHAR_CREATE.
enum AppearanceSlot : std::size_t { body_type = 0, skin_tone, head, hair_style, hair_color, beard, kAppearanceSlots };
inline constexpr const char* kAppearanceSlotNames[kAppearanceSlots] = {"body_type", "skin_tone", "head",
                                                                       "hair_style", "hair_color", "beard"};

struct RaceData {
    std::uint8_t race_id = 0;
    std::string code;
    Faction faction = Faction::none;
    bool enabled = true;
    std::array<std::uint8_t, kAppearanceSlots> options{};  // valid values: 0 .. options-1
};

struct ClassData {
    std::uint8_t class_id = 0;
    std::string code;
    bool enabled = true;
};

struct StartPosition {
    Position position;
    std::uint32_t zone_id = 0;
    std::uint32_t intro_text_id = 0;
};

class CharacterData {
public:
    // Fills the stores; every problem goes to `errors` (startup fails if any).
    void load(const nlohmann::json& characters, const nlohmann::json& start_positions, const nlohmann::json& names,
              std::vector<std::string>& errors);

    const RaceData* race(std::uint8_t race_id) const;
    const ClassData* class_data(std::uint8_t class_id) const;
    bool allowed(std::uint8_t race_id, std::uint8_t class_id) const;
    const StartPosition* start(std::uint8_t race_id) const;
    const NameFilter& name_filter() const { return name_filter_; }

    const std::unordered_map<std::uint8_t, RaceData>& races() const { return races_; }
    const std::unordered_map<std::uint8_t, ClassData>& classes() const { return classes_; }

private:
    std::unordered_map<std::uint8_t, RaceData> races_;
    std::unordered_map<std::uint8_t, ClassData> classes_;
    std::set<std::pair<std::uint8_t, std::uint8_t>> allowed_;
    std::unordered_map<std::uint8_t, StartPosition> starts_;
    NameFilter name_filter_;
};

}  // namespace tf::characters
