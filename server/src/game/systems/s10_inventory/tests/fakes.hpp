// Fakes of the systems that 10 calls (09 items, 03 stats, 05 combat) and
// helpers shared by the inventory tests.
#pragma once

#include "game/core/contracts/s03_stats.hpp"
#include "game/core/contracts/s05_combat.hpp"
#include "game/core/contracts/s09_items.hpp"
#include "game/core/contracts/s10_inventory.hpp"
#include "game/systems/s10_inventory/inventory.hpp"
#include "tests/support/test_world.hpp"

#include <memory>
#include <set>
#include <unordered_map>

namespace tf::s10::test {

// Item templates used by the tests (ids 1001-1100 match the warrior's starting items).
enum Items : std::uint32_t {
    kSword = 1001, kChest = 1050, kLegs = 1051, kBread = 1100,
    kGreatsword = 2001, kShield = 2002, kDagger = 2003, kHelmLevel10 = 2004, kOre = 2005,
    kBag = 2006, kGreenRing = 2007, kPlate = 2008, kRobe = 2009,
};

class FakeItems final : public IItems {
public:
    FakeItems() {
        add(kSword, 13, 5);
        add(kChest, 5, 3);
        add(kLegs, 9, 3);
        add(kBread, 0, 1, 20);
        add(kGreatsword, 15, 10);
        add(kShield, 16, 6);
        add(kDagger, 13, 4);
        add(kHelmLevel10, 1, 12).required_level = 10;
        add(kOre, 0, 1, 20);
        add(kBag, 20, 1).bag_slots = 6;
        add(kGreenRing, 11, 8).quality = ItemQuality::uncommon;
        add(kPlate, 5, 15);
        add(kRobe, 5, 4);
    }
    ItemInfo& add(std::uint32_t id, std::uint8_t inventory_type, std::uint16_t item_level, std::uint32_t max_stack = 1) {
        ItemInfo& item = items[id];
        item.id = id;
        item.inventory_type = inventory_type;
        item.item_level = item_level;
        item.max_stack = max_stack;
        return item;
    }
    const ItemInfo* info(std::uint32_t item_id) const override {
        auto it = items.find(item_id);
        return it == items.end() ? nullptr : &it->second;
    }
    bool can_use(const Player&, std::uint32_t item_id) const override { return !forbidden.contains(item_id); }
    std::uint64_t next_item_guid() override { return ++last_guid; }

    std::unordered_map<std::uint32_t, ItemInfo> items;
    std::set<std::uint32_t> forbidden{kPlate};  // no proficiency for these
    std::uint64_t last_guid = 1000;
};

class FakeStats final : public IUnitStats {
public:
    std::uint32_t health(const Entity&) const override { return 100; }
    std::uint32_t max_health(const Entity&) const override { return 100; }
    bool is_alive(const Entity&) const override { return alive; }
    std::int32_t modify_health(Entity&, std::int32_t delta) override { return delta; }
    void set_health(Entity&, std::uint32_t) override {}
    PowerType power_type(const Entity&) const override { return PowerType::none; }
    std::uint32_t power(const Entity&) const override { return 0; }
    std::uint32_t max_power(const Entity&) const override { return 0; }
    std::int32_t modify_power(Entity&, std::int32_t delta) override { return delta; }
    std::uint32_t stat(const Entity&, Stat) const override { return 0; }
    std::uint32_t armor(const Entity&) const override { return 0; }
    void recalculate(Entity&) override { ++recalculations; }

    bool alive = true;
    int recalculations = 0;
};

class FakeCombat final : public ICombat {
public:
    std::uint32_t deal_damage(Entity&, Entity&, std::uint32_t amount, DamageSchool, std::uint32_t, bool, bool) override { return amount; }
    std::uint32_t heal(Entity&, Entity&, std::uint32_t amount, std::uint32_t) override { return amount; }
    bool in_combat(const Entity&) const override { return fighting; }
    bool can_attack(const Entity&, const Entity&) const override { return true; }
    void add_threat(Entity&, const Entity&, float) override {}
    ObjectGuid top_threat(const Entity&) const override { return {}; }

    bool fighting = false;
};

// A world with system 10 and the fakes installed, and one player in it.
struct Fixture {
    explicit Fixture(std::uint8_t class_id = 1, std::uint8_t level = 1) : client(tw.connect()) {
        tw.world().services().provide<IItems>(items);
        tw.world().services().provide<IUnitStats>(stats);
        tw.world().services().provide<ICombat>(combat);
        player = &tw.spawn_player(client, {.name = "Aldara", .class_id = class_id, .level = level});
        inventory = dynamic_cast<Inventory*>(tw.world().services().get<IInventory>());
    }

    // Puts `count` of item_id directly at (container, slot); returns its guid.
    std::uint64_t put(std::uint8_t container, std::uint8_t slot, std::uint32_t item_id, std::uint32_t count = 1) {
        const std::uint64_t guid = items->next_item_guid();
        player->get_or_add<InventoryState>().slots[{container, slot}] = {guid, item_id, count};
        return guid;
    }
    const ItemStack* at(std::uint8_t container, std::uint8_t slot) const {
        const auto* state = player->get<InventoryState>();
        if (!state) return nullptr;
        auto it = state->slots.find({container, slot});
        return it == state->slots.end() ? nullptr : &it->second;
    }
    std::uint32_t total(std::uint32_t item_id) const {
        std::uint32_t sum = 0;
        for (const auto& entry : player->get<InventoryState>()->slots) {
            if (entry.second.item_id == item_id) sum += entry.second.count;
        }
        return sum;
    }

    tf::test::TestWorld tw{{"s10_inventory"}};
    tf::test::FakeClient client;
    std::shared_ptr<FakeItems> items = std::make_shared<FakeItems>();
    std::shared_ptr<FakeStats> stats = std::make_shared<FakeStats>();
    std::shared_ptr<FakeCombat> combat = std::make_shared<FakeCombat>();
    Player* player = nullptr;
    Inventory* inventory = nullptr;
};

// Error code of an SMSG_INVENTORY_ERROR (or 0xFF if malformed).
inline std::uint8_t error_of(const Packet& packet) {
    ByteBuffer copy(std::span(packet.payload.data()));
    copy.read_u32();
    return copy.read_u8().value_or(0xFF);
}

inline std::uint8_t code(InventoryError error) { return static_cast<std::uint8_t>(error); }

}  // namespace tf::s10::test
