// Loading and saving the death state (07, R14) in characters.character_death.
#pragma once

#include "game/core/character_store.hpp"
#include "game/systems/s07_death/death_data.hpp"

namespace tf {
class World;
}

namespace tf::death {

CharacterPart make_character_part(World& world, const DeathConfig& config);

}  // namespace tf::death
