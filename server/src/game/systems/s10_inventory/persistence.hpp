// Loads and saves character_inventory (server/sql/characters/10_001_inventory.sql)
// through the CharacterStore: one row per carried item, rewritten on every save
// inside the character's save transaction.
#pragma once

#include "game/core/character_store.hpp"

namespace tf::s10 {

CharacterPart make_character_part();

}  // namespace tf::s10
