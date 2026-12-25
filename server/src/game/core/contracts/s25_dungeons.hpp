// Contract of system 25 (dungeon copies, R22-R28 of docs/sistemas/20-progresion-extra.md).
// The owner system implements it and provides it in install(); others get it from
// world.services().get<IDungeons>(). Adding a method is fine; changing or removing
// one breaks other systems: avoid it.
#pragma once

#include "game/core/entity.hpp"

#include <cstdint>
#include <optional>

namespace tf {

// Map ids of the copies: they fit in the u16 of the chunk messages.
constexpr std::uint32_t kFirstInstanceMap = 1000;
constexpr std::uint32_t kLastInstanceMap = 65000;

constexpr bool is_instance_map(std::uint32_t map_id) {
    return map_id >= kFirstInstanceMap && map_id <= kLastInstanceMap;
}

class IDungeons {
public:
    virtual ~IDungeons() = default;
    // The dungeon of a copy's map; 0 if the map is not one.
    virtual std::uint32_t dungeon_of_map(std::uint32_t map_id) const = 0;
    // Where a player inside a copy comes out (the entrance they used); also where
    // they appear if the copy no longer exists when they come back.
    virtual std::optional<Position> exit_for(const Player& player) const = 0;
    // Where a player who dies in a copy comes back to life.
    virtual std::optional<Position> respawn_for(const Player& player) const = 0;
    // 02: a player saved inside a copy may go on there: it is still open and
    // still theirs or their group's.
    virtual bool can_return(const Player& /*player*/) const { return false; }
    // 05: the damage a creature of a copy does, for the size of the group.
    virtual float damage_multiplier(const Entity& /*creature*/) const { return 1.0f; }
    // 08: the same for the damage given as a part of the victim's health, which
    // uses this one instead of damage_multiplier().
    virtual float mechanic_multiplier(const Entity& /*creature*/) const { return 1.0f; }
};

}  // namespace tf
