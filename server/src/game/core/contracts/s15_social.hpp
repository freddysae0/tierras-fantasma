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
    // --- Added by 15 ------------------------------------------------------
    // are_friends() above means *mutual* friendship (R5): each has the other.
    // group_members() returns the members in join order (oldest first),
    // online or not; 12 (loot) and 04 (shared XP) filter by distance.
    // Not pure, so the fakes of other systems keep compiling; 15 overrides them.
    virtual ObjectGuid group_leader(std::uint32_t /*group_id*/) const { return {}; }  // empty if no such group
    virtual std::uint8_t group_loot_method(std::uint32_t /*group_id*/) const { return 0; }  // LootMethod (common/opcodes.hpp)
    virtual std::uint8_t group_loot_threshold(std::uint32_t /*group_id*/) const { return 0; }  // minimum item quality to roll
    virtual ObjectGuid group_master_looter(std::uint32_t /*group_id*/) const { return {}; }  // empty unless LOOT_MASTER
    // Bits of the player's guild rank (GuildRight in systems/s15_social; 0 =
    // no guild): bit 0 read guild chat, 1 write, 2 read officers, 3 write officers.
    virtual std::uint32_t guild_rights(const Player& /*player*/) const { return 0; }
    // R6: shown offline to friends; 14 refuses whispers from outside group and guild.
    virtual bool appears_offline(const Player& /*player*/) const { return false; }
};

}  // namespace tf
