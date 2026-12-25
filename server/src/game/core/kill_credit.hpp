// Who shares a dead creature (docs/sistemas/04, R5 and R17; 16, R12): whoever
// tapped it or, in a group, its living members close to the corpse and on the
// same map. The same people for the experience (04) and for the quests (16).
#pragma once

#include "game/core/game_events.hpp"

#include <vector>

namespace tf {

class World;

constexpr float kKillShareTiles = 40.0f;

// Without a group, only who tapped it (or gave the last blow, if nobody did),
// wherever it is. Empty if that is not a player in the world.
std::vector<Player*> kill_sharers(World& world, const CreatureKilled& event, float max_tiles = kKillShareTiles);

}  // namespace tf
