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

    // --- Added by system 21 (defaults keep older fakes compiling) ---------
    // Entities that World does not store (13's gathering nodes...): the
    // caller keeps `entity` alive until remove_entity. Players and creatures
    // use PlayerEnteredWorld / EntitySpawned instead.
    virtual void add_entity(Entity& /*entity*/) {}
    virtual void remove_entity(ObjectGuid /*entity*/) {}
    // True if `player`'s client knows `entity` (05: never target what you cannot see).
    virtual bool can_see(const Player& /*player*/, ObjectGuid /*entity*/) const { return true; }
    // Who may see `entity` has changed without it moving (07: it is now a ghost,
    // or alive again): decides it at once instead of at the next batch.
    virtual void refresh(Entity& /*entity*/) {}
};

// How an entity looks in SMSG_OBJECT_CREATE when it is neither a player nor a
// creature (13's nodes), or to override what 21 would send. object_type is an
// ObjectType value (common/opcodes.hpp).
struct ObjectDisplay : Component {
    std::uint8_t object_type = 3;  // OBJECT_GAMEOBJECT
    std::uint32_t template_id = 0;
    std::string name;
    std::uint8_t level = 0;
    Faction faction = Faction::none;
};

}  // namespace tf
