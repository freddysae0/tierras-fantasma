// Contract of system 12 (docs/sistemas/12-botin.md). The owner system implements it and
// provides it in install(); others get it from world.services().get<ILoot>().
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

struct LootItem {
    std::uint32_t item_id = 0;
    std::uint32_t count = 0;
    std::uint32_t quest = 0;  // it only falls with this quest, and is for whoever has it
};

class ILoot {
public:
    virtual ~ILoot() = default;
    // Rolls a loot table with a seed (deterministic for tests and breaches).
    virtual std::vector<LootItem> roll(std::uint32_t loot_table_id, std::uint64_t seed) const = 0;
    // Gives items/money straight to a player (breach rewards, quests): mail if bags are full.
    virtual void grant(Player& player, const std::vector<LootItem>& items, std::uint64_t money) = 0;
    // True if `corpse` has loot that `player` may open (21 uses it for the "lootable" sparkle).
    // Not pure, so fakes written by other systems keep compiling.
    virtual bool is_lootable_by(ObjectGuid /*corpse*/, const Player& /*player*/) const { return false; }
    // The corpse has to stay: somebody is rolling for its loot, or has just done it (08 asks).
    virtual bool holds_corpse(ObjectGuid /*corpse*/) const { return false; }
    // Rewards from grant() still waiting for bag space (items + 1 if there is money).
    virtual std::size_t pending_count(const Player& /*player*/) const { return 0; }
    // Whether that table, or one it points to, may give the item (16: where to look for it).
    virtual bool can_drop(std::uint32_t /*loot_table_id*/, std::uint32_t /*item_id*/) const { return false; }
};

}  // namespace tf
