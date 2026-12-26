// The base data of a character: the row of `characters` (name, race, class,
// level, position, appearance, at_login...). Loaded and saved through the
// CharacterStore like every other system's data (core/character_store.hpp).
#pragma once

#include "game/core/character_store.hpp"
#include "game/core/entity.hpp"

#include <cstdint>

namespace tf {
class World;
}

namespace tf::characters {

// at_login mask (same values as WoW where they apply).
inline constexpr std::uint32_t kAtLoginRename = 1;
inline constexpr std::uint32_t kAtLoginFirstLogin = 32;
inline constexpr std::uint32_t kAtLoginNewWorld = 256;  // ours: the land under its saved position is gone

// State of 02 that only 02 uses (Appearance is public, in the contract).
struct CharacterInfo : Component {
    std::uint32_t zone_id = 0;
    std::uint32_t at_login = 0;
    std::uint32_t played_total_s = 0;  // as loaded; the session time is added on save
    std::uint64_t entered_ms = 0;      // world clock when it entered
    bool online = false;
    bool logout_resting = false;
    // Increased by every snapshot (R51). Mutable: CharacterPart::snapshot
    // receives a const Player, and the revision is bookkeeping of the save.
    mutable std::int64_t save_revision = 0;
};

CharacterPart make_base_part(World& world);

}  // namespace tf::characters
