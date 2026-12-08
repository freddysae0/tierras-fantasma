// Contract of system 07 (docs/sistemas/07-muerte-y-resurreccion.md). The owner system implements it and
// provides it in install(); others get it from world.services().get<IDeath>().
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

class IDeath {
public:
    virtual ~IDeath() = default;
    // Called by 05 when a player's health reaches 0.
    virtual void kill_player(Player& player, ObjectGuid killer) = 0;
    virtual bool is_ghost(const Player& player) const = 0;  // ánima
    virtual void resurrect(Player& player, float health_fraction) = 0;
};

}  // namespace tf
