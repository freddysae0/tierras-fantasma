// Contract of system 04 (docs/sistemas/04-experiencia-y-niveles.md). The owner system implements it and
// provides it in install(); others get it from world.services().get<IExperience>().
// Adding a method is fine (implement it in the owner, fake it in tests);
// changing or removing one breaks other systems: avoid it.
#pragma once

#include "game/core/entity.hpp"
#include "game/core/game_events.hpp"

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace tf {

class IExperience {
public:
    virtual ~IExperience() = default;
    // The single entry point for experience (04 R2). Returns the XP actually
    // granted after racial bonus and rest. context: e.g. creature entry, region id.
    virtual std::uint32_t grant_xp(Player& player, std::uint32_t amount, XpSource source, std::uint32_t context = 0) = 0;
    virtual std::uint32_t xp_for_next_level(std::uint8_t level) const = 0;
    // XP a creature of `creature_level` gives a player of `player_level` (base, solo, no bonus).
    virtual std::uint32_t creature_base_xp(std::uint8_t player_level, std::uint8_t creature_level) const = 0;
    virtual std::uint8_t gray_level(std::uint8_t player_level) const = 0;
    virtual std::uint8_t max_level() const = 0;
    // Added by 04 itself. Not pure (default 0 / no-op) so existing fakes keep compiling.
    virtual std::uint32_t xp(const Player& /*player*/) const { return 0; }       // XP inside the current level
    virtual std::uint32_t rest_xp(const Player& /*player*/) const { return 0; }  // rested reserve
    // Sets the level through the same level-up flow (19's audited GM command, 04 R21). XP in level -> 0.
    virtual void set_level(Player& /*player*/, std::uint8_t /*level*/) {}
};

}  // namespace tf
