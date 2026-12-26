// Fakes of the systems 12 talks to (08, 07, 10, 11, 15, 16) and a fixture: a
// world with only s12_loot, these fakes provided and a test loot table.
#pragma once

#include "game/core/contracts/s07_death.hpp"
#include "game/core/contracts/s08_creatures.hpp"
#include "game/core/contracts/s09_items.hpp"
#include "game/core/contracts/s10_inventory.hpp"
#include "game/core/contracts/s11_mail.hpp"
#include "game/core/contracts/s11_money.hpp"
#include "game/core/contracts/s15_social.hpp"
#include "game/core/contracts/s16_quests.hpp"
#include "game/systems/s12_loot/loot_service.hpp"
#include "tests/support/test_world.hpp"
#include "tests/tf_test.hpp"

#include <map>
#include <memory>
#include <set>
#include <vector>

namespace tf::test::s12 {

class FakeCreatures final : public ICreatures {
public:
    std::map<std::uint32_t, CreatureInfo> infos;
    std::vector<ObjectGuid> looted_corpses;
    void corpse_looted(ObjectGuid creature) override { looted_corpses.push_back(creature); }
    const CreatureInfo* info(std::uint32_t entry) const override {
        auto it = infos.find(entry);
        return it == infos.end() ? nullptr : &it->second;
    }
    Creature* spawn(std::uint32_t, const Position&) override { return nullptr; }
    void despawn(ObjectGuid) override {}
    bool has_npc_flag(const Creature&, NpcFlag) const override { return false; }
};

// Bags measured in item units: `capacity` per player (default 100).
class FakeInventory final : public IInventory {
public:
    std::map<std::uint64_t, std::map<std::uint32_t, std::uint32_t>> bags;
    std::map<std::uint64_t, std::uint32_t> capacity;

    std::uint32_t used(const Player& p) const {
        std::uint32_t total = 0;
        if (auto it = bags.find(p.guid().raw); it != bags.end()) {
            for (const auto& [item, count] : it->second) total += count;
        }
        return total;
    }
    std::uint32_t room(const Player& p) const {
        auto it = capacity.find(p.guid().raw);
        const std::uint32_t cap = it == capacity.end() ? 100 : it->second;
        return cap > used(p) ? cap - used(p) : 0;
    }
    bool can_store(const Player& p, std::uint32_t, std::uint32_t count) const override { return room(p) >= count; }
    AddItemResult add_item(Player& p, std::uint32_t item, std::uint32_t count, bool allow_partial) override {
        const std::uint32_t fits = std::min(room(p), count);
        if (fits < count && !allow_partial) return {false, 0};
        if (fits > 0) bags[p.guid().raw][item] += fits;
        return {fits == count, fits};
    }
    bool remove_item(Player&, std::uint32_t, std::uint32_t) override { return false; }
    std::uint32_t count_item(const Player& p, std::uint32_t item) const override {
        auto it = bags.find(p.guid().raw);
        if (it == bags.end()) return 0;
        auto c = it->second.find(item);
        return c == it->second.end() ? 0 : c->second;
    }
    std::uint32_t free_slots(const Player& p) const override { return room(p); }
    std::uint32_t equipped_item(const Player&, std::uint8_t) const override { return 0; }
    float average_item_level(const Player&) const override { return 0.0f; }
};

class FakeMoney final : public IMoney {
public:
    std::map<std::uint64_t, std::uint64_t> wallet;

    std::uint64_t money(const Player& p) const override {
        auto it = wallet.find(p.guid().raw);
        return it == wallet.end() ? 0 : it->second;
    }
    bool modify_money(Player& p, std::int64_t delta, MoneyReason) override {
        wallet[p.guid().raw] = static_cast<std::uint64_t>(static_cast<std::int64_t>(money(p)) + delta);
        return true;
    }
};

class FakeMail final : public IMail {
public:
    std::vector<SystemMail> letters;
    bool works = true;
    bool send_system_mail(const SystemMail& mail) override {
        if (!works) return false;
        letters.push_back(mail);
        return true;
    }
};

class FakeDeath final : public IDeath {
public:
    std::set<std::uint64_t> dead;
    void kill_player(Player& p, ObjectGuid) override { dead.insert(p.guid().raw); }
    bool is_ghost(const Player& p) const override { return dead.contains(p.guid().raw); }
    void resurrect(Player& p, float) override { dead.erase(p.guid().raw); }
    State death_state(const Player& p) const override { return dead.contains(p.guid().raw) ? State::corpse : State::alive; }
};

class FakeSocial final : public ISocial {
public:
    std::map<std::uint64_t, std::uint32_t> group_of;
    LootMethod method = LootMethod::LOOT_FREE;
    std::uint8_t threshold = 2;
    ObjectGuid master;
    std::uint8_t group_loot_method(std::uint32_t) const override { return static_cast<std::uint8_t>(method); }
    std::uint8_t group_loot_threshold(std::uint32_t) const override { return threshold; }
    ObjectGuid group_master_looter(std::uint32_t) const override { return master; }
    std::uint32_t group_id(const Player& p) const override {
        auto it = group_of.find(p.guid().raw);
        return it == group_of.end() ? 0 : it->second;
    }
    std::vector<ObjectGuid> group_members(std::uint32_t group) const override {
        std::vector<ObjectGuid> out;
        for (const auto& [guid, g] : group_of) {
            if (g == group) out.push_back(ObjectGuid{guid});
        }
        return out;
    }
    std::uint32_t guild_id(const Player&) const override { return 0; }
    bool is_ignoring(const Player&, const Player&) const override { return false; }
    bool are_friends(const Player&, const Player&) const override { return false; }
};

// Qualities by item (common if not listed); who cannot wear what.
class FakeItems final : public IItems {
public:
    std::map<std::uint32_t, ItemInfo> infos;
    std::set<std::pair<std::uint64_t, std::uint32_t>> cannot_use;
    void add(std::uint32_t id, ItemQuality quality, std::uint8_t inventory_type) {
        ItemInfo item;
        item.id = id;
        item.quality = quality;
        item.inventory_type = inventory_type;
        infos[id] = item;
    }
    const ItemInfo* info(std::uint32_t id) const override {
        auto it = infos.find(id);
        return it == infos.end() ? nullptr : &it->second;
    }
    bool can_use(const Player& p, std::uint32_t item) const override { return !cannot_use.contains({p.guid().raw, item}); }
    std::uint64_t next_item_guid() override { return 1; }
};

class FakeQuests final : public IQuests {
public:
    std::set<std::uint32_t> active;
    bool is_quest_complete(const Player&, std::uint32_t) const override { return false; }
    bool has_quest(const Player&, std::uint32_t quest) const override { return active.contains(quest); }
};

constexpr std::uint32_t kWolfEntry = 500;
constexpr std::uint32_t kTestTable = 9001;  // two sure items (+ a quest item) and money from 08

// World with s12_loot, the fakes and table 9001 added to the real ones.
struct Fixture {
    TestWorld tw{{"s12_loot"}};
    std::shared_ptr<FakeCreatures> creatures = std::make_shared<FakeCreatures>();
    std::shared_ptr<FakeInventory> inventory = std::make_shared<FakeInventory>();
    std::shared_ptr<FakeMoney> money = std::make_shared<FakeMoney>();
    std::shared_ptr<FakeDeath> death = std::make_shared<FakeDeath>();
    std::vector<LootCleared> cleared;
    std::vector<ItemLooted> looted;

    Fixture() {
        auto& services = tw.world().services();
        services.provide<ICreatures>(creatures);
        services.provide<IInventory>(inventory);
        services.provide<IMoney>(money);
        services.provide<IDeath>(death);
        CreatureInfo wolf;
        wolf.entry = kWolfEntry;
        wolf.loot_id = kTestTable;
        wolf.money_min = 7;
        wolf.money_max = 7;
        creatures->infos[kWolfEntry] = wolf;
        const auto error = service().tables().add_file(nlohmann::json::parse(R"({ "tables": [ { "loot_id": 9001, "entries": [
            { "item": 601, "chance": 100000, "min": 2, "max": 2 },
            { "item": 407, "chance": 100000 },
            { "item": 950, "chance": 100000, "quest": 77 } ] } ] })"), "fixture");
        TF_CHECK_EQ(error, std::string());
        tw.world().events().subscribe<LootCleared>([this](const LootCleared& e) { cleared.push_back(e); });
        tw.world().events().subscribe<ItemLooted>([this](const ItemLooted& e) { looted.push_back(e); });
    }

    loot::LootService& service() { return *dynamic_cast<loot::LootService*>(tw.world().services().get<ILoot>()); }

    Creature& add_wolf(Position at = {0, 10.0f, 10.0f}) {
        auto creature = std::make_unique<Creature>(ObjectGuid::make(GuidType::creature, tw.world().next_counter(GuidType::creature)));
        creature->entry = kWolfEntry;
        creature->level = 3;
        creature->position = at;
        return tw.world().add_creature(std::move(creature));
    }

    void kill(Creature& creature, const Player* tapper) {
        const ObjectGuid tap = tapper ? tapper->guid() : ObjectGuid{};
        tw.world().events().publish(CreatureKilled{creature.guid(), creature.entry, creature.level, tap, tap});
    }
};

inline Packet first(FakeClient& client, Opcode opcode) {
    auto packet = client.expect(opcode);
    TF_CHECK(packet.has_value());
    return packet ? std::move(*packet) : Packet{opcode, {}};
}

struct LootResponse {
    std::uint64_t target = 0;
    std::uint32_t loot_id = 0;
    LootResult result = LootResult::LOOT_FAILED;
    std::uint32_t money = 0;
    struct Item { std::uint8_t slot; std::uint32_t entry; std::uint32_t count; std::uint8_t state; };
    std::vector<Item> items;
};

inline LootResponse read_response(Packet packet) {
    auto& in = packet.payload;
    LootResponse r;
    r.target = in.read_u64().value_or(0);
    r.loot_id = in.read_u32().value_or(0);
    r.result = static_cast<LootResult>(in.read_u8().value_or(0xFF));
    r.money = in.read_u32().value_or(0);
    const auto n = in.read_u8().value_or(0);
    for (std::uint8_t i = 0; i < n; ++i) {
        LootResponse::Item item;
        item.slot = in.read_u8().value_or(0);
        item.entry = in.read_u32().value_or(0);
        item.count = in.read_u32().value_or(0);
        item.state = in.read_u8().value_or(0);
        r.items.push_back(item);
    }
    return r;
}

inline LootResult failed_result(Packet packet) {
    auto& in = packet.payload;
    in.read_u32();
    in.read_u32();
    in.read_u8();
    return static_cast<LootResult>(in.read_u8().value_or(0xFF));
}

}  // namespace tf::test::s12
