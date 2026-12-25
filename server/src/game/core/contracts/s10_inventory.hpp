// Contract of system 10 (docs/sistemas/10-inventario-y-equipo.md). The owner system implements it and
// provides it in install(); others get it from world.services().get<IInventory>().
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

struct AddItemResult {
    bool ok = false;           // everything fitted
    std::uint32_t added = 0;   // how many were stored
};

class IInventory {
public:
    virtual ~IInventory() = default;
    virtual bool can_store(const Player& player, std::uint32_t item_id, std::uint32_t count) const = 0;
    // All or nothing unless allow_partial. Publishes ItemAdded.
    virtual AddItemResult add_item(Player& player, std::uint32_t item_id, std::uint32_t count, bool allow_partial = false) = 0;
    // Removes from bags (not equipped). False if there are not enough. Publishes ItemRemoved.
    virtual bool remove_item(Player& player, std::uint32_t item_id, std::uint32_t count) = 0;
    virtual std::uint32_t count_item(const Player& player, std::uint32_t item_id) const = 0;
    virtual std::uint32_t free_slots(const Player& player) const = 0;
    virtual std::uint32_t equipped_item(const Player& player, std::uint8_t slot) const = 0;  // 0 = empty
    // Average item level of the equipment (18 uses it for the battle power summary).
    virtual float average_item_level(const Player& player) const = 0;

    // --- added by 09 ---
    // Instance guid (IItems::instance) in an equipment slot; 0 = empty. 09 uses
    // it for the durability loss on death. Default body so existing fakes keep
    // compiling: 10 must override it.
    virtual std::uint64_t equipped_item_guid(const Player& /*player*/, std::uint8_t /*slot*/) const { return 0; }
    // Using an item: what lies in a slot of the backpack or a bag (its instance
    // guid; 0 = nothing, or something worn), and taking one unit of it out.
    // take_one tells the client and publishes ItemRemoved; false if it is not there.
    virtual std::uint64_t stored_item_guid(const Player& /*player*/, std::uint8_t /*container*/, std::uint8_t /*slot*/) const { return 0; }
    virtual bool take_one(Player& /*player*/, std::uint64_t /*item_guid*/) { return false; }
};

}  // namespace tf
