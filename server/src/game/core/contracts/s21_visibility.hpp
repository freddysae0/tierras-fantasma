// Contract of system 21 (docs/sistemas/21-movimiento-y-visibilidad.md). The owner system implements it and
// provides it in install(); others get it from world.services().get<IVisibility>().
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

struct Packet;

class IVisibility {
public:
    virtual ~IVisibility() = default;
    // Players whose visibility range includes `position` (same map).
    virtual std::vector<Player*> players_near(const Position& position, float radius) = 0;
    virtual std::vector<Entity*> entities_near(const Position& position, float radius) = 0;
    // Sends to every player that can see `source` (and to itself if it is a player and include_self).
    virtual void send_to_nearby(const Entity& source, const Packet& packet, bool include_self) = 0;
    // Edge-to-edge distance in tiles (centres minus radii, never negative).
    virtual float distance(const Entity& a, const Entity& b) const = 0;
    // Moves an entity server-side (creatures, teleports): updates grids and notifies.
    virtual void relocate(Entity& entity, const Position& to) = 0;
};

}  // namespace tf
