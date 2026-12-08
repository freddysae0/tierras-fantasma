// Contract of system 15 (docs/sistemas/15-social-grupos-y-hermandades.md). The owner system implements it and
// provides it in install(); others get it from world.services().get<ISocial>().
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

class ISocial {
public:
    virtual ~ISocial() = default;
    virtual std::uint32_t group_id(const Player& player) const = 0;  // 0 = no group
    virtual std::vector<ObjectGuid> group_members(std::uint32_t group_id) const = 0;
    virtual std::uint32_t guild_id(const Player& player) const = 0;  // 0 = no guild
    virtual bool is_ignoring(const Player& who, const Player& sender) const = 0;
    virtual bool are_friends(const Player& a, const Player& b) const = 0;

    // --- Added by system 14 (chat). Not pure so 15 keeps compiling until it
    // overrides it. ---------------------------------------------------------
    // Online and offline members of the guild (14 delivers guild chat to the online ones).
    virtual std::vector<ObjectGuid> guild_members(std::uint32_t /*guild_id*/) const { return {}; }
};

}  // namespace tf
