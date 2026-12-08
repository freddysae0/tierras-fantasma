// Contract of system 20 (docs/sistemas/20-progresion-extra.md). The owner system implements it and
// provides it in install(); others get it from world.services().get<IProgression>().
// Adding a method is fine (implement it in the owner, fake it in tests);
// changing or removing one breaks other systems: avoid it.
//
// Who uses it: 14 shows the chosen title next to the name in chat, 21 sends it
// in SMSG_OBJECT_CREATE, 18 grants the titles of the PvP ranks, 19 (GM) reads it.
#pragma once

#include "common/opcodes.hpp"
#include "game/core/entity.hpp"

#include <cstdint>
#include <string_view>

namespace tf {

class IProgression {
public:
    virtual ~IProgression() = default;
    virtual bool has_achievement(const Player& player, std::uint32_t achievement_id) const = 0;
    virtual std::uint32_t achievement_points(const Player& player) const = 0;
    virtual bool has_title(const Player& player, std::uint32_t title_id) const = 0;
    // The title shown next to the name (0 = none) and whether chat shows it (R12).
    virtual std::uint32_t active_title(const Player& player) const = 0;
    virtual bool show_title_in_chat(const Player& player) const = 0;
    // Grants a title from another system (PvP rank of 18, events, GM). Sends
    // SMSG_TITLE_EARNED. False if the title does not exist or is already owned.
    // source_ref is stored for audits, e.g. "pvp_rank:3".
    virtual bool grant_title(Player& player, std::uint32_t title_id, std::string_view source_ref) = 0;
    // Lifetime statistic of the character (SMSG_STATISTICS).
    virtual std::uint32_t statistic(const Player& player, StatisticId stat) const = 0;
};

}  // namespace tf
