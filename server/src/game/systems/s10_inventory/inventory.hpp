// Inventory and equipment of a character (docs/sistemas/10-inventario-y-equipo.md).
//
// The state is a map (container, slot) -> stack. Every operation works on a
// *copy* of that map, checks the whole result and only then replaces the
// original: a move is applied entirely or not at all (never half a swap).
//
//   container 0      the character: 0-16 equipment, 17-20 bags, 21-36 backpack
//   container 1-4    the bag equipped in slot 17-20
#pragma once

#include "common/packet.hpp"
#include "game/core/contracts/s10_inventory.hpp"
#include "game/core/entity.hpp"
#include "game/systems/s10_inventory/inventory_rules.hpp"

#include <compare>
#include <cstdint>
#include <deque>
#include <map>
#include <optional>
#include <utility>
#include <vector>

namespace tf {
class World;
struct ItemInfo;
}  // namespace tf

namespace tf::s10 {

struct SlotKey {
    std::uint8_t container = 0;
    std::uint8_t slot = 0;
    auto operator<=>(const SlotKey&) const = default;
};

struct ItemStack {
    std::uint64_t guid = 0;  // item instance (created by system 09)
    std::uint32_t item_id = 0;
    std::uint32_t count = 1;
    bool operator==(const ItemStack&) const = default;
};

using Slots = std::map<SlotKey, ItemStack>;

// Component of each Player.
struct InventoryState : Component {
    Slots slots;
    // Flood limit: requests counted in the current one-second window.
    std::uint64_t window_start_ms = 0;
    std::uint32_t window_requests = 0;
    // Last replies by request_id: a repeated request gets the same answer (R23).
    std::deque<std::pair<std::uint32_t, Packet>> recent_replies;
};

// Result of an operation: an error (nothing changed) or the update packet.
struct OpResult {
    std::optional<InventoryError> error;
    Packet update{};
    bool ok() const { return !error; }
};

class Inventory final : public IInventory {
public:
    Inventory(World& world, InventoryRules rules) : world_(world), rules_(std::move(rules)) {}

    const InventoryRules& rules() const { return rules_; }

    // --- requests of the client (each returns the reply to send) ---
    OpResult swap(Player& player, std::uint32_t request_id, SlotKey src, std::uint64_t src_guid, SlotKey dst,
                  std::uint64_t dst_guid);
    OpResult split(Player& player, std::uint32_t request_id, SlotKey src, std::uint64_t src_guid, SlotKey dst,
                   std::uint32_t count);
    OpResult equip(Player& player, std::uint32_t request_id, SlotKey src, std::uint64_t src_guid);
    OpResult autostore(Player& player, std::uint32_t request_id, SlotKey src, std::uint64_t src_guid);
    OpResult destroy(Player& player, std::uint32_t request_id, SlotKey at, std::uint64_t guid, std::uint32_t count,
                     bool confirm);

    // Stores without sending anything (starting items, before SMSG_INVENTORY_FULL).
    // `update` (optional) receives the SMSG_INVENTORY_UPDATE that add_item sends.
    AddItemResult add_item_quiet(Player& player, std::uint32_t item_id, std::uint32_t count, bool allow_partial,
                                 Packet* update = nullptr);
    // Every container size and every occupied slot.
    Packet full_packet(const Player& player) const;
    // First storage slot holding item_id, if any.
    std::optional<SlotKey> find_in_storage(const Player& player, std::uint32_t item_id) const;

    // --- IInventory ---
    bool can_store(const Player& player, std::uint32_t item_id, std::uint32_t count) const override;
    AddItemResult add_item(Player& player, std::uint32_t item_id, std::uint32_t count, bool allow_partial = false) override;
    bool remove_item(Player& player, std::uint32_t item_id, std::uint32_t count) override;
    std::uint32_t count_item(const Player& player, std::uint32_t item_id) const override;
    std::uint32_t free_slots(const Player& player) const override;
    std::uint32_t equipped_item(const Player& player, std::uint8_t slot) const override;
    std::uint64_t equipped_item_guid(const Player& player, std::uint8_t slot) const override;
    float average_item_level(const Player& player) const override;
    std::uint64_t stored_item_guid(const Player& player, std::uint8_t container, std::uint8_t slot) const override;
    bool take_one(Player& player, std::uint64_t item_guid) override;

private:
    void sync_instances(Player& player, const Slots& before, const Slots& after);
    const ItemInfo* info(std::uint32_t item_id) const;
    std::uint8_t container_size(const Slots& slots, std::uint8_t container) const;
    // Backpack, then each equipped bag, in order: where loose items go.
    std::vector<SlotKey> storage_slots(const Slots& slots) const;
    std::optional<SlotKey> free_storage_slot(const Slots& slots) const;
    // Moves src onto dst: to an empty slot, merging stacks or swapping.
    void move(Slots& slots, SlotKey src, SlotKey dst) const;
    // A two-hand weapon and an off-hand item cannot be equipped together (R5-R6).
    std::optional<InventoryError> resolve_two_hand(Slots& next, const Slots& before) const;
    std::optional<InventoryError> validate(const Player& player, const Slots& before, const Slots& next) const;
    std::optional<InventoryError> check_equip(const Player& player, std::uint8_t slot, const ItemStack& stack) const;
    // Stores up to count units in storage; new stacks get guids only if allocate.
    std::uint32_t fill(Slots& slots, const ItemInfo& item, std::uint32_t count, bool allocate) const;
    // Replaces the state with `next`: events, stats and the update packet.
    OpResult commit(Player& player, Slots next, std::uint32_t request_id);
    OpResult fail(InventoryError error) const { return {error, {}}; }

    World& world_;
    InventoryRules rules_;
};

// SMSG_INVENTORY_ERROR for a request.
Packet error_packet(std::uint32_t request_id, InventoryError error);

}  // namespace tf::s10
