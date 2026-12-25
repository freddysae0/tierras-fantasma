#include "game/systems/s10_inventory/inventory.hpp"

#include "common/log.hpp"
#include "common/metrics.hpp"
#include "game/core/contracts/s03_stats.hpp"
#include "game/core/contracts/s05_combat.hpp"
#include "game/core/contracts/s09_items.hpp"
#include "game/core/game_events.hpp"
#include "game/world.hpp"

#include <algorithm>
#include <set>

namespace tf::s10 {

namespace {

const Slots kEmpty;

const Slots& slots_of(const Player& player) {
    const auto* state = player.get<InventoryState>();
    return state ? state->slots : kEmpty;
}

const ItemStack* find(const Slots& slots, SlotKey key) {
    auto it = slots.find(key);
    return it == slots.end() ? nullptr : &it->second;
}

std::uint64_t guid_at(const Slots& slots, SlotKey key) {
    const ItemStack* stack = find(slots, key);
    return stack ? stack->guid : 0;
}

bool is_equipment(SlotKey key) { return key.container == 0 && key.slot < kEquipmentSlotCount; }
bool is_bag_slot(SlotKey key) {
    return key.container == 0 && key.slot >= kBagSlotStart && key.slot < kBagSlotStart + kBagSlotCount;
}

void write_slot(ByteBuffer& b, SlotKey key, const ItemStack* stack) {
    b.write_u8(key.container);
    b.write_u8(key.slot);
    b.write_u64(stack ? stack->guid : 0);
    b.write_u32(stack ? stack->item_id : 0);
    b.write_u32(stack ? stack->count : 0);
}

}  // namespace

Packet error_packet(std::uint32_t request_id, InventoryError error) {
    Packet packet{Opcode::SMSG_INVENTORY_ERROR, {}};
    packet.payload.write_u32(request_id);
    packet.payload.write_u8(static_cast<std::uint8_t>(error));
    return packet;
}

// ------------------------------------------------------------ helpers ---

const ItemInfo* Inventory::info(std::uint32_t item_id) const {
    auto* items = world_.services().get<IItems>();
    return items ? items->info(item_id) : nullptr;
}

std::uint8_t Inventory::container_size(const Slots& slots, std::uint8_t container) const {
    if (container == 0) return rules_.backpack_size;
    if (container > kBagSlotCount) return 0;
    const ItemStack* bag = find(slots, {0, static_cast<std::uint8_t>(kBagSlotStart + container - 1)});
    if (!bag) return 0;
    const ItemInfo* bag_info = info(bag->item_id);
    return bag_info ? bag_info->bag_slots : 0;
}

std::vector<SlotKey> Inventory::storage_slots(const Slots& slots) const {
    std::vector<SlotKey> out;
    for (std::uint8_t s = kBackpackStart; s < rules_.backpack_end(); ++s) out.push_back({0, s});
    for (std::uint8_t c = 1; c <= kBagSlotCount; ++c) {
        const std::uint8_t size = container_size(slots, c);
        for (std::uint8_t s = 0; s < size; ++s) out.push_back({c, s});
    }
    return out;
}

std::optional<SlotKey> Inventory::free_storage_slot(const Slots& slots) const {
    for (SlotKey key : storage_slots(slots)) {
        if (!slots.contains(key)) return key;
    }
    return std::nullopt;
}

void Inventory::move(Slots& slots, SlotKey src, SlotKey dst) const {
    ItemStack moving = slots.at(src);
    auto target = slots.find(dst);
    if (target == slots.end()) {  // to an empty slot
        slots.erase(src);
        slots[dst] = moving;
        return;
    }
    const ItemInfo* item = info(moving.item_id);
    const std::uint32_t max_stack = item ? item->max_stack : 1;
    if (target->second.item_id == moving.item_id && max_stack > 1 && target->second.count < max_stack) {
        // Same template with room: merge, the rest stays in the source (R11).
        const std::uint32_t moved = std::min(moving.count, max_stack - target->second.count);
        target->second.count += moved;
        if (moved == moving.count) {
            slots.erase(src);
        } else {
            slots[src].count -= moved;
        }
        return;
    }
    slots[src] = target->second;  // swap (R10)
    target->second = moving;
}

std::optional<InventoryError> Inventory::resolve_two_hand(Slots& next, const Slots& before) const {
    const ItemStack* main = find(next, {0, kSlotMainHand});
    const ItemStack* off = find(next, {0, kSlotOffHand});
    if (!main || !off) return std::nullopt;
    const ItemInfo* main_info = info(main->item_id);
    if (!main_info || main_info->inventory_type != rules_.two_hand_type) return std::nullopt;

    // The item that was already there gives way to the one just equipped.
    const bool off_is_new = guid_at(before, {0, kSlotOffHand}) != off->guid;
    const SlotKey loser{0, off_is_new ? kSlotMainHand : kSlotOffHand};
    const ItemStack moving = next.at(loser);
    next.erase(loser);
    auto free = free_storage_slot(next);
    if (!free) return InventoryError::INV_FULL;
    next[*free] = moving;
    return std::nullopt;
}

std::optional<InventoryError> Inventory::check_equip(const Player& player, std::uint8_t slot, const ItemStack& stack) const {
    auto* items = world_.services().get<IItems>();
    if (!items) return InventoryError::INV_INTERNAL_ERROR;
    const ItemInfo* item = items->info(stack.item_id);
    if (!item || item->inventory_type == 0) return InventoryError::INV_NOT_EQUIPPABLE;
    if (!rules_.accepts(slot, item->inventory_type)) return InventoryError::INV_WRONG_SLOT;
    if (slot == kSlotOffHand && item->inventory_type == rules_.one_hand_type && !rules_.can_dual_wield(player.class_id)) {
        return InventoryError::INV_CANT_DUAL_WIELD;
    }
    if (item->required_level > player.level) return InventoryError::INV_CANT_EQUIP_LEVEL;
    if (!items->can_use(player, stack.item_id)) return InventoryError::INV_CANT_EQUIP_PROFICIENCY;
    return std::nullopt;
}

std::optional<InventoryError> Inventory::validate(const Player& player, const Slots& before, const Slots& next) const {
    // A bag that leaves its slot must be empty (R13).
    for (std::uint8_t c = 1; c <= kBagSlotCount; ++c) {
        const SlotKey bag_slot{0, static_cast<std::uint8_t>(kBagSlotStart + c - 1)};
        if (guid_at(before, bag_slot) == guid_at(next, bag_slot)) continue;
        for (const auto& entry : before) {
            if (entry.first.container == c) return InventoryError::INV_BAG_NOT_EMPTY;
        }
    }

    // Equipment changes: dead characters change nothing; armor not in combat.
    bool equipment_changed = false;
    bool armor_changed = false;
    for (std::uint8_t s = 0; s < kEquipmentSlotCount; ++s) {
        if (guid_at(before, {0, s}) == guid_at(next, {0, s})) continue;
        equipment_changed = true;
        armor_changed = armor_changed || rules_.slots[s].armor;
    }
    if (equipment_changed) {
        if (auto* stats = world_.services().get<IUnitStats>(); stats && !stats->is_alive(player)) {
            return InventoryError::INV_DEAD;
        }
    }
    if (armor_changed) {
        if (auto* combat = world_.services().get<ICombat>(); combat && combat->in_combat(player)) {
            return InventoryError::INV_CANT_EQUIP_IN_COMBAT;
        }
    }

    for (const auto& [key, stack] : next) {
        // The slot must exist.
        if (key.container == 0) {
            if (key.slot >= rules_.backpack_end()) return InventoryError::INV_INVALID_SLOT;
        } else if (key.slot >= container_size(next, key.container)) {
            return InventoryError::INV_INVALID_SLOT;
        }
        // Items that arrived at this slot must be valid there.
        if (guid_at(before, key) == stack.guid) continue;
        if (is_equipment(key)) {
            if (auto error = check_equip(player, key.slot, stack)) return error;
        } else if (is_bag_slot(key)) {
            const ItemInfo* item = info(stack.item_id);
            if (!item || item->bag_slots == 0) return InventoryError::INV_NOT_A_BAG;
        }
    }
    return std::nullopt;
}

std::uint32_t Inventory::fill(Slots& slots, const ItemInfo& item, std::uint32_t count, bool allocate) const {
    const std::uint32_t max_stack = std::max<std::uint32_t>(item.max_stack, 1);
    std::uint32_t left = count;
    const auto storage = storage_slots(slots);
    for (SlotKey key : storage) {  // first, complete the stacks that have room
        if (left == 0) break;
        auto it = slots.find(key);
        if (it == slots.end() || it->second.item_id != item.id || it->second.count >= max_stack) continue;
        const std::uint32_t added = std::min(left, max_stack - it->second.count);
        it->second.count += added;
        left -= added;
    }
    auto* items = world_.services().get<IItems>();
    for (SlotKey key : storage) {  // then, new stacks in empty slots
        if (left == 0) break;
        if (slots.contains(key)) continue;
        const std::uint32_t added = std::min(left, max_stack);
        slots[key] = {allocate && items ? items->next_item_guid() : 0, item.id, added};
        left -= added;
    }
    return count - left;
}

// 10 keeps where each item is; 09 keeps each instance (durability, binding,
// ledger). After every change, new guids become 09 instances, guids that are
// gone are destroyed there and changed stack sizes are updated.
void Inventory::sync_instances(Player& player, const Slots& before, const Slots& after) {
    auto* items = world_.services().get<IItems>();
    if (!items) return;
    std::map<std::uint64_t, const ItemStack*> old_by_guid, new_by_guid;
    for (const auto& [key, stack] : before) {
        if (stack.guid) old_by_guid[stack.guid] = &stack;
    }
    for (const auto& [key, stack] : after) {
        if (stack.guid) new_by_guid[stack.guid] = &stack;
    }
    for (const auto& [guid, stack] : new_by_guid) {
        auto it = old_by_guid.find(guid);
        if (it == old_by_guid.end()) {
            items->adopt_instance(player, guid, stack->item_id, stack->count, ItemSource::inventory);
        } else if (it->second->count != stack->count) {
            items->set_instance_count(player, guid, stack->count);
        }
    }
    for (const auto& [guid, stack] : old_by_guid) {
        if (!new_by_guid.contains(guid)) items->destroy_instance(player, guid, ItemSource::inventory);
    }
}

OpResult Inventory::commit(Player& player, Slots next, std::uint32_t request_id) {
    auto& state = player.get_or_add<InventoryState>();
    Slots before = std::exchange(state.slots, std::move(next));
    const Slots& after = state.slots;
    sync_instances(player, before, after);

    std::set<SlotKey> changed;
    for (const auto& [key, stack] : before) {
        const ItemStack* now = find(after, key);
        if (!now || !(*now == stack)) changed.insert(key);
    }
    for (const auto& entry : after) {
        if (!before.contains(entry.first)) changed.insert(entry.first);
    }

    bool equipment_changed = false;
    for (std::uint8_t s = 0; s < kEquipmentSlotCount; ++s) {
        const ItemStack* old_stack = find(before, {0, s});
        const ItemStack* new_stack = find(after, {0, s});
        if ((old_stack ? old_stack->guid : 0) == (new_stack ? new_stack->guid : 0)) continue;
        equipment_changed = true;
        if (old_stack) world_.events().publish(ItemUnequipped{player.guid(), s, old_stack->item_id});
        if (new_stack) world_.events().publish(ItemEquipped{player.guid(), s, new_stack->item_id});
    }
    if (equipment_changed) {
        if (auto* stats = world_.services().get<IUnitStats>()) stats->recalculate(player);
    }

    OpResult result;
    result.update.opcode = Opcode::SMSG_INVENTORY_UPDATE;
    ByteBuffer& b = result.update.payload;
    b.write_u32(request_id);
    b.write_u8(kBagSlotCount + 1);
    for (std::uint8_t c = 0; c <= kBagSlotCount; ++c) {
        b.write_u8(c);
        b.write_u8(container_size(after, c));
    }
    b.write_u8(static_cast<std::uint8_t>(changed.size()));
    for (SlotKey key : changed) write_slot(b, key, find(after, key));
    return result;
}

// ------------------------------------------------- client requests ---

OpResult Inventory::swap(Player& player, std::uint32_t request_id, SlotKey src, std::uint64_t src_guid, SlotKey dst,
                         std::uint64_t dst_guid) {
    const Slots& current = slots_of(player);
    if (src == dst) return fail(InventoryError::INV_INVALID_SLOT);
    if (src_guid == 0 || guid_at(current, src) != src_guid || guid_at(current, dst) != dst_guid) {
        return fail(InventoryError::INV_ITEM_NOT_FOUND);  // R24: stale or forged request
    }
    Slots next = current;
    move(next, src, dst);
    if (auto error = resolve_two_hand(next, current)) return fail(*error);
    if (auto error = validate(player, current, next)) return fail(*error);
    return commit(player, std::move(next), request_id);
}

OpResult Inventory::split(Player& player, std::uint32_t request_id, SlotKey src, std::uint64_t src_guid, SlotKey dst,
                          std::uint32_t count) {
    const Slots& current = slots_of(player);
    const ItemStack* source = find(current, src);
    if (!source || src_guid == 0 || source->guid != src_guid) return fail(InventoryError::INV_ITEM_NOT_FOUND);
    if (count == 0 || count >= source->count || src == dst) return fail(InventoryError::INV_INVALID_COUNT);
    auto* items = world_.services().get<IItems>();
    const ItemInfo* item = info(source->item_id);
    if (!items || !item) return fail(InventoryError::INV_INTERNAL_ERROR);

    Slots next = current;
    next[src].count -= count;
    auto target = next.find(dst);
    if (target == next.end()) {
        next[dst] = {items->next_item_guid(), source->item_id, count};  // a new instance, same total
    } else if (target->second.item_id == source->item_id && target->second.count + count <= item->max_stack) {
        target->second.count += count;
    } else {
        return fail(InventoryError::INV_CANT_STACK);
    }
    if (auto error = validate(player, current, next)) return fail(*error);
    return commit(player, std::move(next), request_id);
}

OpResult Inventory::equip(Player& player, std::uint32_t request_id, SlotKey src, std::uint64_t src_guid) {
    const Slots& current = slots_of(player);
    const ItemStack* source = find(current, src);
    if (!source || src_guid == 0 || source->guid != src_guid) return fail(InventoryError::INV_ITEM_NOT_FOUND);
    if (is_equipment(src) || is_bag_slot(src)) return fail(InventoryError::INV_INVALID_SLOT);  // already worn
    const ItemInfo* item = info(source->item_id);
    if (!item) return fail(InventoryError::INV_INTERNAL_ERROR);

    // Candidate slots in order (ring 1 before 2...); the first free one wins (R8).
    std::vector<SlotKey> candidates;
    if (item->bag_slots > 0 || item->inventory_type == rules_.bag_type) {
        for (std::uint8_t s = 0; s < kBagSlotCount; ++s) candidates.push_back({0, static_cast<std::uint8_t>(kBagSlotStart + s)});
    } else {
        if (item->inventory_type == 0) return fail(InventoryError::INV_NOT_EQUIPPABLE);
        for (std::uint8_t s = 0; s < kEquipmentSlotCount; ++s) {
            if (!rules_.accepts(s, item->inventory_type)) continue;
            if (s == kSlotOffHand && item->inventory_type == rules_.one_hand_type && !rules_.can_dual_wield(player.class_id)) continue;
            candidates.push_back({0, s});
        }
    }
    if (candidates.empty()) return fail(InventoryError::INV_WRONG_SLOT);
    SlotKey target = candidates.front();
    for (SlotKey key : candidates) {
        if (!current.contains(key)) {
            target = key;
            break;
        }
    }
    return swap(player, request_id, src, src_guid, target, guid_at(current, target));
}

OpResult Inventory::autostore(Player& player, std::uint32_t request_id, SlotKey src, std::uint64_t src_guid) {
    const Slots& current = slots_of(player);
    if (src_guid == 0 || guid_at(current, src) != src_guid) return fail(InventoryError::INV_ITEM_NOT_FOUND);
    if (!is_equipment(src) && !is_bag_slot(src)) return fail(InventoryError::INV_INVALID_SLOT);  // already stored
    Slots next = current;
    const ItemStack moving = next.at(src);
    next.erase(src);  // a bag being removed cannot receive itself
    auto free = free_storage_slot(next);
    if (!free) return fail(InventoryError::INV_FULL);
    next[*free] = moving;
    if (auto error = validate(player, current, next)) return fail(*error);
    return commit(player, std::move(next), request_id);
}

OpResult Inventory::destroy(Player& player, std::uint32_t request_id, SlotKey at, std::uint64_t guid, std::uint32_t count,
                            bool confirm) {
    const Slots& current = slots_of(player);
    const ItemStack* stack = find(current, at);
    if (!stack || guid == 0 || stack->guid != guid) return fail(InventoryError::INV_ITEM_NOT_FOUND);
    if (count == 0 || count > stack->count) return fail(InventoryError::INV_INVALID_COUNT);
    const ItemInfo* item = info(stack->item_id);
    const auto quality = item ? item->quality : ItemQuality::common;
    if (quality >= ItemQuality::uncommon && !confirm) return fail(InventoryError::INV_CONFIRM_REQUIRED);  // R15

    const std::uint32_t item_id = stack->item_id;
    Slots next = current;
    if (count == stack->count) {
        next.erase(at);
    } else {
        next[at].count -= count;  // R16
    }
    if (auto error = validate(player, current, next)) return fail(*error);
    OpResult result = commit(player, std::move(next), request_id);
    world_.events().publish(ItemRemoved{player.guid(), item_id, count});
    metrics().increment("items_destroyed_by_player_total");
    log::info("inventory.destroy", {{"character_guid", player.guid().raw},
                                    {"item_id", item_id},
                                    {"quality", static_cast<int>(quality)},
                                    {"count", count}});
    return result;
}

// ------------------------------------------------------- contract ---

AddItemResult Inventory::add_item_quiet(Player& player, std::uint32_t item_id, std::uint32_t count, bool allow_partial,
                                        Packet* update) {
    const ItemInfo* item = info(item_id);
    if (!item || count == 0) return {};
    if (!allow_partial && !can_store(player, item_id, count)) return {};
    Slots next = slots_of(player);
    const std::uint32_t added = fill(next, *item, count, true);
    if (added == 0) return {};
    OpResult result = commit(player, std::move(next), 0);
    if (update) *update = std::move(result.update);
    world_.events().publish(ItemAdded{player.guid(), item_id, added});
    return {added == count, added};
}

AddItemResult Inventory::add_item(Player& player, std::uint32_t item_id, std::uint32_t count, bool allow_partial) {
    Packet update{};
    AddItemResult result = add_item_quiet(player, item_id, count, allow_partial, &update);
    if (result.added > 0) world_.send_to(player, std::move(update));
    return result;
}

bool Inventory::can_store(const Player& player, std::uint32_t item_id, std::uint32_t count) const {
    const ItemInfo* item = info(item_id);
    if (!item) return false;
    Slots copy = slots_of(player);
    return fill(copy, *item, count, false) == count;
}

bool Inventory::remove_item(Player& player, std::uint32_t item_id, std::uint32_t count) {
    if (count == 0 || count_item(player, item_id) < count) return false;
    Slots next = slots_of(player);
    std::uint32_t left = count;
    for (SlotKey key : storage_slots(next)) {
        if (left == 0) break;
        auto it = next.find(key);
        if (it == next.end() || it->second.item_id != item_id) continue;
        const std::uint32_t taken = std::min(left, it->second.count);
        left -= taken;
        if (taken == it->second.count) {
            next.erase(it);
        } else {
            it->second.count -= taken;
        }
    }
    world_.send_to(player, commit(player, std::move(next), 0).update);
    world_.events().publish(ItemRemoved{player.guid(), item_id, count});
    return true;
}

std::uint32_t Inventory::count_item(const Player& player, std::uint32_t item_id) const {
    const Slots& slots = slots_of(player);
    std::uint32_t total = 0;
    for (SlotKey key : storage_slots(slots)) {
        const ItemStack* stack = find(slots, key);
        if (stack && stack->item_id == item_id) total += stack->count;
    }
    return total;
}

std::uint32_t Inventory::free_slots(const Player& player) const {
    const Slots& slots = slots_of(player);
    std::uint32_t free = 0;
    for (SlotKey key : storage_slots(slots)) free += slots.contains(key) ? 0 : 1;
    return free;
}

std::uint32_t Inventory::equipped_item(const Player& player, std::uint8_t slot) const {
    if (slot >= kBagSlotStart + kBagSlotCount) return 0;
    const ItemStack* stack = find(slots_of(player), {0, slot});
    return stack ? stack->item_id : 0;
}

std::uint64_t Inventory::equipped_item_guid(const Player& player, std::uint8_t slot) const {
    if (slot >= kBagSlotStart + kBagSlotCount) return 0;
    const ItemStack* stack = find(slots_of(player), {0, slot});
    return stack ? stack->guid : 0;
}

std::uint64_t Inventory::stored_item_guid(const Player& player, std::uint8_t container, std::uint8_t slot) const {
    const Slots& slots = slots_of(player);
    const auto storage = storage_slots(slots);
    const SlotKey key{container, slot};
    if (std::find(storage.begin(), storage.end(), key) == storage.end()) return 0;
    const ItemStack* stack = find(slots, key);
    return stack ? stack->guid : 0;
}

bool Inventory::take_one(Player& player, std::uint64_t item_guid) {
    if (item_guid == 0) return false;
    Slots next = slots_of(player);
    for (SlotKey key : storage_slots(next)) {
        auto it = next.find(key);
        if (it == next.end() || it->second.guid != item_guid) continue;
        const std::uint32_t item_id = it->second.item_id;
        if (--it->second.count == 0) next.erase(it);
        world_.send_to(player, commit(player, std::move(next), 0).update);
        world_.events().publish(ItemRemoved{player.guid(), item_id, 1});
        return true;
    }
    return false;
}

float Inventory::average_item_level(const Player& player) const {
    const Slots& slots = slots_of(player);
    std::uint32_t total = 0;
    for (std::uint8_t s = 0; s < kEquipmentSlotCount; ++s) {
        const ItemStack* stack = find(slots, {0, s});
        const ItemInfo* item = stack ? info(stack->item_id) : nullptr;
        if (!item) continue;
        total += item->item_level;
        // A two-hand weapon also fills the off hand.
        if (s == kSlotMainHand && item->inventory_type == rules_.two_hand_type && !slots.contains({0, kSlotOffHand})) {
            total += item->item_level;
        }
    }
    return static_cast<float>(total) / kEquipmentSlotCount;
}

std::optional<SlotKey> Inventory::find_in_storage(const Player& player, std::uint32_t item_id) const {
    const Slots& slots = slots_of(player);
    for (SlotKey key : storage_slots(slots)) {
        const ItemStack* stack = find(slots, key);
        if (stack && stack->item_id == item_id) return key;
    }
    return std::nullopt;
}

Packet Inventory::full_packet(const Player& player) const {
    const Slots& slots = slots_of(player);
    Packet packet{Opcode::SMSG_INVENTORY_FULL, {}};
    ByteBuffer& b = packet.payload;
    b.write_u8(kBagSlotCount + 1);
    for (std::uint8_t c = 0; c <= kBagSlotCount; ++c) {
        b.write_u8(c);
        b.write_u8(container_size(slots, c));
    }
    b.write_u8(static_cast<std::uint8_t>(slots.size()));
    for (const auto& [key, stack] : slots) write_slot(b, key, &stack);
    return packet;
}

}  // namespace tf::s10
