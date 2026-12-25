// Contract of system 21 (docs/sistemas/21-movimiento-y-visibilidad.md), movement
// side. The owner system implements it and provides it in install(); others get
// it from world.services().get<IMovement>().
// Adding a method is fine (implement it in the owner, fake it in tests);
// changing or removing one breaks other systems: avoid it.
#pragma once

#include "game/core/entity.hpp"

namespace tf {

class IMovement {
public:
    virtual ~IMovement() = default;
    // Speed in tiles per second (the server's, never the client's).
    virtual float speed(const Entity& entity) const = 0;
    // Changes the speed (06 slows and hastes, 17 mounts). The player's client
    // gets it in the next SMSG_MOVE_ACK.
    virtual void set_speed(Entity& entity, float tiles_per_second) = 0;
    // True while the entity walks (05 cancels casts that need standing still).
    virtual bool is_moving(const Entity& entity) const = 0;

    // --- Added by system 08 (default keeps older fakes compiling) ----------
    // The floor or a blow moves a player (dx, dy) tiles, sliding along walls. It
    // is not a teleport: the player's own inputs still count on top of it.
    virtual void carry(Player& /*player*/, float /*dx*/, float /*dy*/) {}
};

}  // namespace tf
