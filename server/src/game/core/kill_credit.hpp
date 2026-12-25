// Who shares a dead creature (docs/sistemas/04, R5 and R17; 16, R12): whoever
// claimed it or, in a group, its members. The group is the one that claimed it:
// whoever leaves it afterwards leaves the kill too.
#pragma once

#include "game/core/game_events.hpp"

#include <vector>

namespace tf {

class World;

constexpr float kKillShareTiles = 40.0f;

// Those with a right to it, in the world or not (12: the loot): the group that
// claimed it as it is now or, if it broke up, as it was; without a group, only
// who claimed it (or gave the last blow, if nobody did).
std::vector<ObjectGuid> kill_owners(World& world, const CreatureKilled& event);

// Of those, the ones alive, on the map of the corpse and close to it: the same
// people for the experience (04) and for the quests (16).
std::vector<Player*> kill_sharers(World& world, const CreatureKilled& event, float max_tiles = kKillShareTiles);

}  // namespace tf
