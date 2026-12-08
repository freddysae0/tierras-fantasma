// Fakes of the systems 11 calls (08 creatures, 09 items, 10 inventory,
// 05 combat, 06 spells, 03 stats) and helpers shared by the s11 tests.
#pragma once

#include "common/byte_buffer.hpp"
#include "common/packet.hpp"
#include "game/core/contracts/s03_stats.hpp"
#include "game/core/contracts/s05_combat.hpp"
#include "game/core/contracts/s06_spells.hpp"
#include "game/core/contracts/s08_creatures.hpp"
#include "game/core/contracts/s09_items.hpp"
#include "game/core/contracts/s10_inventory.hpp"
#include "game/core/contracts/s11_money.hpp"
#include "game/core/game_events.hpp"
#include "game/systems/s11_economy/economy.hpp"
#include "game/world.hpp"
#include "tests/support/test_world.hpp"

#include <map>
#include <memory>
#include <set>
#include <unordered_map>

namespace tf::s11::test {

// Templates used by the tests: the real ids of s09_items and vendors.json.
enum Items : std::uint32_t {
    kBread = 300,       // 25 c, sells for 6
    kPotion = 304,      // limited stock (10, every 600 s) at vendor 103
    kBandage = 307,     // batch of 5 for 200 c at vendor 103
    kSword = 100,       // sells for 17
    kOre = 2005,        // not sold by any vendor
    kBoundRing = 241,   // bound on pickup in the fake
    kQuestItem = 1,     // quest item in the fake
};
constexpr std::uint32_t kSupplier = 103;  // vendors.json: innkeeper of the Sello (supplies)
constexpr std::uint32_t kArmorer = 102;   // merchant of the Sello (arms, armor, repair)

class FakeItems final : public IItems {
public:
    FakeItems() {
        add(kBread, 25, 6, 20);
        add(kPotion, 100, 25, 5);
        add(kBandage, 40, 10, 20);
        add(kSword, 68, 17, 1);
        add(kOre, 10, 2, 20);
        add(kBoundRing, 1464, 366, 1).bonding = static_cast<std::uint8_t>(ItemBonding::on_pickup);
        add(kQuestItem, 0, 5, 1).bonding = static_cast<std::uint8_t>(ItemBonding::quest);
    }
    ItemInfo& add(std::uint32_t id, std::uint32_t buy, std::uint32_t sell, std::uint32_t stack) {
        ItemInfo& item = items[id];
        item.id = id;
        item.buy_price = buy;
        item.sell_price = sell;
        item.max_stack = stack;
        return item;
    }
    const ItemInfo* info(std::uint32_t item_id) const override {
        auto it = items.find(item_id);
        return it == items.end() ? nullptr : &it->second;
    }
    bool can_use(const Player&, std::uint32_t) const override { return true; }
    std::uint64_t next_item_guid() override { return ++last_guid; }

    std::vector<const ItemInstance*> instances(const Player&) const override {
        std::vector<const ItemInstance*> out;
        for (const auto& i : owned) out.push_back(&i);
        return out;
    }
    std::uint64_t repair_cost(const Player&, std::uint64_t) const override { return pending_repair; }
    RepairResult repair(Player& player, std::uint64_t) override {
        auto* money = money_service;
        if (!money || !money->modify_money(player, -static_cast<std::int64_t>(pending_repair), MoneyReason::repair)) return {false, pending_repair};
        const std::uint64_t cost = pending_repair;
        pending_repair = 0;
        return {true, cost};
    }

    std::unordered_map<std::uint32_t, ItemInfo> items;
    std::vector<ItemInstance> owned;     // instances shown to the bound check
    std::uint64_t pending_repair = 0;    // what repairing everything costs
    IMoney* money_service = nullptr;
    std::uint64_t last_guid = 1000;
};

// Bags by template: player guid -> entry -> count, with a total capacity.
class FakeInventory final : public IInventory {
public:
    explicit FakeInventory(World& world) : world_(world) {}

    std::uint32_t capacity = 100;  // items per player
    std::optional<int> fail_adds_after;  // fault injection: after N successful adds, one fails

    bool can_store(const Player& player, std::uint32_t, std::uint32_t count) const override {
        return total(player) + count <= capacity;
    }
    AddItemResult add_item(Player& player, std::uint32_t item_id, std::uint32_t count, bool) override {
        if (fail_adds_after) {  // fails exactly once, after that many successful adds
            if (*fail_adds_after == 0) {
                fail_adds_after.reset();
                return {};
            }
            --*fail_adds_after;
        }
        if (!can_store(player, item_id, count)) return {};
        bags[player.guid().raw][item_id] += count;
        world_.events().publish(ItemAdded{player.guid(), item_id, count});
        return {true, count};
    }
    bool remove_item(Player& player, std::uint32_t item_id, std::uint32_t count) override {
        auto& have = bags[player.guid().raw][item_id];
        if (have < count) return false;
        have -= count;
        world_.events().publish(ItemRemoved{player.guid(), item_id, count});
        return true;
    }
    std::uint32_t count_item(const Player& player, std::uint32_t item_id) const override {
        auto p = bags.find(player.guid().raw);
        if (p == bags.end()) return 0;
        auto it = p->second.find(item_id);
        return it == p->second.end() ? 0 : it->second;
    }
    std::uint32_t free_slots(const Player& player) const override { return capacity - total(player); }
    std::uint32_t equipped_item(const Player&, std::uint8_t) const override { return 0; }
    float average_item_level(const Player&) const override { return 0.0f; }

    void give(const Player& player, std::uint32_t item_id, std::uint32_t count) { bags[player.guid().raw][item_id] += count; }

    std::map<std::uint64_t, std::map<std::uint32_t, std::uint32_t>> bags;

private:
    std::uint32_t total(const Player& player) const {
        std::uint32_t n = 0;
        auto p = bags.find(player.guid().raw);
        if (p != bags.end()) for (const auto& [id, c] : p->second) n += c;
        return n;
    }
    World& world_;
};

class FakeCreatures final : public ICreatures {
public:
    std::map<std::uint32_t, std::uint32_t> flags{{kSupplier, static_cast<std::uint32_t>(NpcFlag::vendor)},
                                                 {kArmorer, static_cast<std::uint32_t>(NpcFlag::vendor) | static_cast<std::uint32_t>(NpcFlag::repair)},
                                                 {7000, static_cast<std::uint32_t>(NpcFlag::mailbox)}};
    const CreatureInfo* info(std::uint32_t) const override { return nullptr; }
    Creature* spawn(std::uint32_t, const Position&) override { return nullptr; }
    void despawn(ObjectGuid) override {}
    bool has_npc_flag(const Creature& creature, NpcFlag flag) const override {
        auto it = flags.find(creature.entry);
        return it != flags.end() && (it->second & static_cast<std::uint32_t>(flag)) != 0;
    }
};

class FakeCombat final : public ICombat {
public:
    std::set<std::uint64_t> fighting;
    std::uint32_t deal_damage(Entity&, Entity&, std::uint32_t a, DamageSchool, std::uint32_t, bool, bool) override { return a; }
    std::uint32_t heal(Entity&, Entity&, std::uint32_t a, std::uint32_t) override { return a; }
    bool in_combat(const Entity& unit) const override { return fighting.contains(unit.guid().raw); }
    bool can_attack(const Entity&, const Entity&) const override { return false; }
    void add_threat(Entity&, const Entity&, float) override {}
    ObjectGuid top_threat(const Entity&) const override { return {}; }
};

class FakeSpells final : public ISpells {
public:
    std::set<std::pair<std::uint64_t, std::uint32_t>> auras;
    bool cast(Entity&, std::uint32_t, ObjectGuid) override { return false; }
    bool apply_aura(Entity& t, std::uint32_t id, ObjectGuid, std::uint32_t) override { return auras.insert({t.guid().raw, id}).second; }
    void remove_aura(Entity& t, std::uint32_t id) override { auras.erase({t.guid().raw, id}); }
    bool has_aura(const Entity& t, std::uint32_t id) const override { return auras.contains({t.guid().raw, id}); }
    bool knows_spell(const Player&, std::uint32_t) const override { return false; }
    void learn_spell(Player&, std::uint32_t) override {}
    std::int32_t aura_stat_modifier(const Entity&, std::uint8_t) const override { return 0; }
};

// A world with s11 and every fake installed.
struct EconomyWorld {
    explicit EconomyWorld(std::string config = "")
        : tw({"s11_economy"}, std::move(config)) {
        items = std::make_shared<FakeItems>();
        inventory = std::make_shared<FakeInventory>(tw.world());
        creatures = std::make_shared<FakeCreatures>();
        combat = std::make_shared<FakeCombat>();
        spells = std::make_shared<FakeSpells>();
        auto& services = tw.world().services();
        services.provide<IItems>(items);
        services.provide<IInventory>(inventory);
        services.provide<ICreatures>(creatures);
        services.provide<ICombat>(combat);
        services.provide<ISpells>(spells);
        items->money_service = services.get<IMoney>();
    }

    IMoney& money() { return *tw.world().services().get<IMoney>(); }

    Creature& npc(std::uint32_t entry, float x = 1.0f, float y = 0.0f, Faction faction = Faction::none) {
        auto creature = std::make_unique<Creature>(ObjectGuid::make(GuidType::creature, tw.world().next_counter(GuidType::creature)));
        creature->entry = entry;
        creature->faction = faction;
        creature->position = {0, x, y, Facing::south};
        return tw.world().add_creature(std::move(creature));
    }

    tf::test::TestWorld tw;
    std::shared_ptr<FakeItems> items;
    std::shared_ptr<FakeInventory> inventory;
    std::shared_ptr<FakeCreatures> creatures;
    std::shared_ptr<FakeCombat> combat;
    std::shared_ptr<FakeSpells> spells;
};

inline ByteBuffer payload_of(const Packet& packet) { return ByteBuffer(std::span(packet.payload.data())); }

struct VendorReply {
    std::uint32_t request_id = 0;
    VendorAction action{};
    VendorResult result{};
    std::uint32_t item_entry = 0, count = 0;
    std::uint64_t money = 0;
};

inline std::optional<VendorReply> vendor_reply(tf::test::FakeClient& client) {
    auto packet = client.expect(Opcode::SMSG_VENDOR_RESULT);
    if (!packet) return std::nullopt;
    auto b = payload_of(*packet);
    VendorReply r;
    r.request_id = *b.read_u32();
    r.action = static_cast<VendorAction>(*b.read_u8());
    r.result = static_cast<VendorResult>(*b.read_u8());
    r.item_entry = *b.read_u32();
    r.count = *b.read_u32();
    r.money = *b.read_u64();
    return r;
}

inline std::int64_t count_rows(db::Database& db, const std::string& sql) {
    auto q = db.prepare(sql);
    q.step();
    return q.column_int(0);
}

}  // namespace tf::s11::test
