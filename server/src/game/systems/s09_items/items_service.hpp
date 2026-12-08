// IItems implementation (docs/sistemas/09-objetos.md): templates, class
// proficiencies, item instances, durability and repair.
//
// Every instance a character owns lives in its ItemInstances component and is
// saved by the "s09_items" CharacterPart. Creating and destroying an instance
// also writes its row and an item_ledger row in one transaction right away.
// Where the item sits (bag, slot) is system 10's business.
#pragma once

#include "game/core/contracts/s09_items.hpp"
#include "game/core/entity.hpp"
#include "game/systems/s09_items/guid_allocator.hpp"
#include "game/systems/s09_items/item_catalog.hpp"

#include <cstdint>
#include <map>
#include <vector>

namespace tf {
class World;
class Session;
}

namespace tf::s09 {

struct ItemInstances : Component {
    std::map<std::uint64_t, ItemInstance> items;  // by guid
};

const char* source_name(ItemSource source);

class ItemsService final : public IItems {
public:
    ItemsService(World& world, ItemCatalog catalog, std::uint64_t guid_block_size);

    // Reserves the first guid block (startup, synchronous).
    void reserve_first_block();

    const ItemCatalog& catalog() const { return catalog_; }

    // --- IItems ---
    const ItemInfo* info(std::uint32_t item_id) const override;
    bool can_use(const Player& player, std::uint32_t item_id) const override;
    std::uint64_t next_item_guid() override;
    const ItemInstance* instance(const Player& player, std::uint64_t guid) const override;
    std::vector<const ItemInstance*> instances(const Player& player) const override;
    std::uint64_t create_instance(Player& player, std::uint32_t item_id, std::uint32_t count, ItemSource source,
                                  ObjectGuid creator = {}) override;
    bool adopt_instance(Player& player, std::uint64_t guid, std::uint32_t item_id, std::uint32_t count,
                        ItemSource source) override;
    bool destroy_instance(Player& player, std::uint64_t guid, ItemSource source) override;
    bool set_instance_count(Player& player, std::uint64_t guid, std::uint32_t count) override;
    bool bind(Player& player, std::uint64_t guid) override;
    bool use_charge(Player& player, std::uint64_t guid) override;
    ItemBonuses bonuses(const Player& player, std::uint64_t guid) const override;
    UnitStatBonuses stat_bonuses(std::uint32_t item_id) const override;
    void apply_death_durability_loss(Player& player, ObjectGuid killer) override;
    void apply_spirit_healer_durability_loss(Player& player) override;
    std::uint64_t repair_cost(const Player& player, std::uint64_t guid) const override;
    RepairResult repair(Player& player, std::uint64_t guid) override;

    // --- used by the system ---
    void send_instance_data(const Player& player, const ItemInstance& item);
    void send_all_instance_data(const Player& player);
    void write_query_response(std::uint32_t entry, Session& session) const;

private:
    bool store_instance(Player& player, std::uint64_t guid, const ItemInfo& item, std::uint32_t count,
                        ItemSource source, ObjectGuid creator);
    ItemInstance* find_mut(Player& player, std::uint64_t guid);
    std::uint64_t cost_of(const ItemInstance& item) const;
    // Lowers durability by pct % of the max; returns true if something changed.
    void lose_durability(Player& player, const std::vector<std::uint64_t>& guids, std::uint32_t pct);
    void send_durability(const Player& player, const std::vector<const ItemInstance*>& items);
    void persist_state(const Player& player, const ItemInstance& item);
    void recalculate_stats(Player& player);
    void request_block_if_needed();

    World& world_;
    ItemCatalog catalog_;
    GuidPool guids_;
};

}  // namespace tf::s09
