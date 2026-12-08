// Fakes of the systems 16 calls (04 experience, 08 creatures, 10 inventory,
// 11 money, 12 loot, 15 social) and a QuestWorld with the test quests of
// server/data/s16_quests/fixtures/.
#pragma once

#include "common/byte_buffer.hpp"
#include "common/packet.hpp"
#include "game/core/contracts/s04_experience.hpp"
#include "game/core/contracts/s08_creatures.hpp"
#include "game/core/contracts/s10_inventory.hpp"
#include "game/core/contracts/s11_money.hpp"
#include "game/core/contracts/s12_loot.hpp"
#include "game/core/contracts/s15_social.hpp"
#include "game/core/game_events.hpp"
#include "game/systems/s16_quests/quests.hpp"
#include "game/systems/s16_quests/reputation.hpp"
#include "game/world.hpp"
#include "tests/support/test_world.hpp"

#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>

namespace tf::s16::test {

constexpr std::uint32_t kGiver = 9101, kEnder = 9102, kTalkNpc = 9103, kWolf = 9201, kHerb = 9301, kQuestItem = 9302;

class FakeCreatures final : public ICreatures {
public:
    std::set<std::uint32_t> unknown{9999};
    mutable CreatureInfo scratch;
    const CreatureInfo* info(std::uint32_t entry) const override {
        if (unknown.contains(entry)) return nullptr;
        scratch.entry = entry;
        return &scratch;
    }
    Creature* spawn(std::uint32_t, const Position&) override { return nullptr; }
    void despawn(ObjectGuid) override {}
    bool has_npc_flag(const Creature&, NpcFlag) const override { return true; }
};

class FakeInventory final : public IInventory {
public:
    explicit FakeInventory(World& world) : world_(world) {}
    bool can_store(const Player&, std::uint32_t, std::uint32_t) const override { return !full; }
    AddItemResult add_item(Player& player, std::uint32_t item_id, std::uint32_t count, bool) override {
        if (full) return {};
        items[item_id] += count;
        world_.events().publish(ItemAdded{player.guid(), item_id, count});
        return {true, count};
    }
    bool remove_item(Player& player, std::uint32_t item_id, std::uint32_t count) override {
        if (items[item_id] < count) return false;
        items[item_id] -= count;
        world_.events().publish(ItemRemoved{player.guid(), item_id, count});
        return true;
    }
    std::uint32_t count_item(const Player&, std::uint32_t item_id) const override {
        auto it = items.find(item_id);
        return it == items.end() ? 0 : it->second;
    }
    std::uint32_t free_slots(const Player&) const override { return full ? 0 : 16; }
    std::uint32_t equipped_item(const Player&, std::uint8_t) const override { return 0; }
    float average_item_level(const Player&) const override { return 0.0f; }

    bool full = false;
    std::map<std::uint32_t, std::uint32_t> items;  // one character per test is enough

private:
    World& world_;
};

class FakeExperience final : public IExperience {
public:
    std::uint32_t grant_xp(Player&, std::uint32_t amount, XpSource source, std::uint32_t) override {
        if (source == XpSource::quest) granted += amount;
        return amount;
    }
    std::uint32_t xp_for_next_level(std::uint8_t) const override { return 1000; }
    std::uint32_t creature_base_xp(std::uint8_t, std::uint8_t) const override { return 0; }
    std::uint8_t gray_level(std::uint8_t level) const override { return level; }
    std::uint8_t max_level() const override { return 60; }
    std::uint32_t granted = 0;
};

class FakeMoney final : public IMoney {
public:
    std::uint64_t money(const Player&) const override { return total; }
    bool modify_money(Player&, std::int64_t delta, MoneyReason) override {
        total = static_cast<std::uint64_t>(static_cast<std::int64_t>(total) + delta);
        return true;
    }
    std::uint64_t total = 0;
};

class FakeLoot final : public ILoot {
public:
    std::vector<LootItem> roll(std::uint32_t, std::uint64_t) const override { return {}; }
    void grant(Player&, const std::vector<LootItem>& items, std::uint64_t) override {
        for (const auto& item : items) granted[item.item_id] += item.count;
    }
    std::map<std::uint32_t, std::uint32_t> granted;
};

class FakeSocial final : public ISocial {
public:
    std::uint32_t group_id(const Player& player) const override { return members.contains(player.guid().raw) ? 1 : 0; }
    std::vector<ObjectGuid> group_members(std::uint32_t) const override {
        std::vector<ObjectGuid> out;
        for (auto raw : members) out.push_back(ObjectGuid{raw});
        return out;
    }
    std::uint32_t guild_id(const Player&) const override { return 0; }
    bool is_ignoring(const Player&, const Player&) const override { return false; }
    bool are_friends(const Player&, const Player&) const override { return false; }
    std::set<std::uint64_t> members;
};

inline std::string fixture_config(const std::string& extra) {
    return "Quests.TemplatesFile = s16_quests/fixtures/test_quests.json\n"
           "Quests.TextsFile = s16_quests/fixtures/test_texts.json\n" + extra;
}

// TestWorld with s16_quests on the fixture and every fake provided.
struct QuestWorld {
    explicit QuestWorld(const std::string& extra_config = "", bool real_content = false)
        : tw({"s16_quests"}, real_content ? extra_config : fixture_config(extra_config)) {
        auto& services = tw.world().services();
        services.provide<ICreatures>(creatures);
        inventory = std::make_shared<FakeInventory>(tw.world());
        services.provide<IInventory>(inventory);
        services.provide<IExperience>(experience);
        services.provide<IMoney>(money);
        tw.tick();  // first tick: validation against 08
    }

    QuestService& quests() { return *static_cast<QuestService*>(tw.world().services().get<IQuests>()); }
    ReputationService& reputation() { return *static_cast<ReputationService*>(tw.world().services().get<IReputation>()); }

    Creature& npc(std::uint32_t entry, float x = 1.0f, float y = 0.0f) {
        auto creature = std::make_unique<Creature>(ObjectGuid::make(GuidType::creature, tw.world().next_counter(GuidType::creature)));
        creature->entry = entry;
        creature->position = {0, x, y, Facing::south};
        return tw.world().add_creature(std::move(creature));
    }

    void kill(Player& player, std::uint32_t entry, int times = 1) {
        for (int i = 0; i < times; ++i) {
            tw.world().events().publish(CreatureKilled{ObjectGuid::make(GuidType::creature, 999), entry, 1, player.guid(), player.guid()});
        }
    }

    tf::test::TestWorld tw;
    std::shared_ptr<FakeCreatures> creatures = std::make_shared<FakeCreatures>();
    std::shared_ptr<FakeInventory> inventory;
    std::shared_ptr<FakeExperience> experience = std::make_shared<FakeExperience>();
    std::shared_ptr<FakeMoney> money = std::make_shared<FakeMoney>();
};

inline ByteBuffer payload_of(const Packet& packet) { return ByteBuffer(std::span(packet.payload.data())); }

inline QuestResult result_of(const Packet& packet) {
    auto b = payload_of(packet);
    b.read_u32();
    return static_cast<QuestResult>(b.read_u8().value_or(0xFF));
}

}  // namespace tf::s16::test
