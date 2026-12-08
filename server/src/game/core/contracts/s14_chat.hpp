// Contract of system 14 (docs/sistemas/14-chat.md). The owner system implements it and
// provides it in install(); others get it from world.services().get<IChat>().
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

class IChat {
public:
    virtual ~IChat() = default;
    // System message (yellow text) to one player.
    virtual void send_system(Player& player, std::string_view text) = 0;
    // System message to everyone online, optionally only one faction.
    virtual void broadcast_system(std::string_view text, Faction faction = Faction::none) = 0;
    virtual bool is_muted(const Player& player) const = 0;
};

}  // namespace tf
