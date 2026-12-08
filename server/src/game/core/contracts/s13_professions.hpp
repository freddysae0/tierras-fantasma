// Contract of system 13 (docs/sistemas/13-profesiones-y-fabricacion.md). The owner system implements it and
// provides it in install(); others get it from world.services().get<IProfessions>().
// Adding a method is fine (implement it in the owner, fake it in tests);
// changing or removing one breaks other systems: avoid it.
#pragma once

#include "game/core/entity.hpp"

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace tf {

// A gathering node in the world (added by 13): a vein or a plant.
struct GatherNodeInfo {
    ObjectGuid guid;
    std::uint32_t node_type = 0;  // s13 nodes.json node_type
    Position position;
    std::uint8_t charges = 0;     // gathers left before it disappears
};

class IProfessions {
public:
    virtual ~IProfessions() = default;
    virtual std::uint16_t skill(const Player& player, std::uint32_t skill_id) const = 0;  // 0 = not learned
    virtual bool knows_recipe(const Player& player, std::uint32_t recipe_id) const = 0;

    // --- Added by system 13 (v0.1). Default bodies so older fakes still compile.
    // Gathering energy (decision C1: "Vigor"), 0..max_vigor.
    virtual std::uint16_t vigor(const Player& /*player*/) const { return 0; }
    // Active gathering nodes (game objects) of a map, e.g. for 21 or the GM tools.
    virtual std::vector<GatherNodeInfo> gather_nodes(std::uint32_t /*map_id*/) const { return {}; }
    // True if the item is a breach supply made by a profession (18 consumes it;
    // its effect lives in 18's data).
    virtual bool is_battle_supply(std::uint32_t /*item_id*/) const { return false; }
};

}  // namespace tf
