// Fakes of the systems 13 talks to (inventory, money, combat, visibility) and
// a fixture: a TestWorld with s13_professions, one player next to the
// stations of data/s13_professions/stations.json and one trainer per profession.
#pragma once

#include "common/packet.hpp"
#include "game/core/contracts/s05_combat.hpp"
#include "game/core/contracts/s08_creatures.hpp"
#include "game/core/contracts/s10_inventory.hpp"
#include "game/core/contracts/s11_money.hpp"
#include "game/core/contracts/s13_professions.hpp"
#include "game/core/contracts/s21_visibility.hpp"
#include "game/core/game_events.hpp"
#include "game/systems/s13_professions/professions.hpp"
#include "tests/support/test_world.hpp"

#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <vector>

namespace tf::s13::test {

class FakeInventory final : public IInventory {
public:
    std::map<std::uint32_t, std::uint32_t> items;
    bool full = false;
    bool can_store(const Player&, std::uint32_t, std::uint32_t) const override { return !full; }
    AddItemResult add_item(Player&, std::uint32_t item_id, std::uint32_t count, bool) override {
        if (full) return {};
        items[item_id] += count;
        return {true, count};
    }
    bool remove_item(Player&, std::uint32_t item_id, std::uint32_t count) override {
        if (items[item_id] < count) return false;
        items[item_id] -= count;
        return true;
    }
    std::uint32_t count_item(const Player&, std::uint32_t item_id) const override {
        auto it = items.find(item_id);
        return it == items.end() ? 0 : it->second;
    }
    std::uint32_t free_slots(const Player&) const override { return full ? 0 : 16; }
    std::uint32_t equipped_item(const Player&, std::uint8_t) const override { return 0; }
    float average_item_level(const Player&) const override { return 1.0f; }
};

class FakeMoney final : public IMoney {
public:
    std::uint64_t copper = 100'000;
    std::vector<MoneyReason> reasons;
    std::uint64_t money(const Player&) const override { return copper; }
    bool modify_money(Player&, std::int64_t delta, MoneyReason reason) override {
        if (delta < 0 && static_cast<std::uint64_t>(-delta) > copper) return false;
        copper = static_cast<std::uint64_t>(static_cast<std::int64_t>(copper) + delta);
        reasons.push_back(reason);
        return true;
    }
};

class FakeCombat final : public ICombat {
public:
    bool fighting = false;
    std::uint32_t deal_damage(Entity&, Entity&, std::uint32_t, DamageSchool, std::uint32_t, bool, bool) override { return 0; }
    std::uint32_t heal(Entity&, Entity&, std::uint32_t, std::uint32_t) override { return 0; }
    bool in_combat(const Entity&) const override { return fighting; }
    bool can_attack(const Entity&, const Entity&) const override { return false; }
    void add_threat(Entity&, const Entity&, float) override {}
    ObjectGuid top_threat(const Entity&) const override { return {}; }
};

class FakeCreatures final : public ICreatures {
public:
    bool attends = true;  // false: the player is dead, of the other faction…
    const CreatureInfo* info(std::uint32_t) const override { return nullptr; }
    Creature* spawn(std::uint32_t, const Position&) override { return nullptr; }
    void despawn(ObjectGuid) override {}
    bool has_npc_flag(const Creature&, NpcFlag flag) const override { return flag == NpcFlag::profession_trainer; }
    bool can_interact(const Player&, const Creature& npc, NpcFlag flag) const override { return attends && has_npc_flag(npc, flag); }
};

class FakeVisibility final : public IVisibility {
public:
    std::set<std::uint64_t> shown;  // game objects added with add_entity
    std::vector<Player*> players_near(const Position&, float) override { return {}; }
    std::vector<Entity*> entities_near(const Position&, float) override { return {}; }
    void send_to_nearby(const Entity&, const Packet&, bool) override {}
    float distance(const Entity&, const Entity&) const override { return 0.0f; }
    void relocate(Entity& entity, const Position& to) override { entity.position = to; }
    void add_entity(Entity& entity) override { shown.insert(entity.guid().raw); }
    void remove_entity(ObjectGuid entity) override { shown.erase(entity.raw); }
};

constexpr std::uint32_t kMining = 1, kHerbalism = 2, kSkinning = 3, kBlacksmithing = 4, kAlchemy = 5;
constexpr std::uint32_t kPick = 500, kSickle = 502, kHammer = 503;
constexpr std::uint32_t kCopperOre = 400, kCopperBar = 402, kStone = 403, kRue = 404, kSage = 405;

inline tf::test::PlayerSpec default_spec() {
    tf::test::PlayerSpec spec;
    spec.level = 30;
    spec.position = Position{0, 12.0f, 10.0f, Facing::south};  // forge 2, anvil 1, alembic 2 tiles away
    return spec;
}

struct Fixture {
    explicit Fixture(tf::test::PlayerSpec spec = default_spec(), std::string config = "Professions.RngSeed = 42\n")
        : tw({"s13_professions"}, std::move(config)), client(tw.connect()) {
        inventory = std::make_shared<FakeInventory>();
        money = std::make_shared<FakeMoney>();
        combat = std::make_shared<FakeCombat>();
        visibility = std::make_shared<FakeVisibility>();
        tw.world().services().provide<IInventory>(inventory);
        tw.world().services().provide<IMoney>(money);
        tw.world().services().provide<ICombat>(combat);
        tw.world().services().provide<IVisibility>(visibility);
        tw.world().services().provide<ICreatures>(creatures);
        player = &tw.spawn_player(client, spec);
        professions = tw.world().services().get<IProfessions>();
        tw.world().events().subscribe<ProfessionSkillUp>([this](const ProfessionSkillUp& e) { skill_ups.push_back(e); });
        tw.world().events().subscribe<ItemCrafted>([this](const ItemCrafted& e) { crafted.push_back(e); });
        tw.world().events().subscribe<ResourceGathered>([this](const ResourceGathered& e) { gathered.push_back(e); });
        tw.world().events().subscribe<EntitySpawned>([this](const EntitySpawned& e) { spawned.push_back(e.entity); });
        tw.world().events().subscribe<EntityDespawned>([this](const EntityDespawned& e) { despawned.push_back(e.entity); });
        for (std::uint32_t entry : {1301u, 1302u, 1304u, 1305u}) {
            auto creature = std::make_unique<Creature>(ObjectGuid::make(GuidType::creature, tw.world().next_counter(GuidType::creature)));
            creature->entry = entry;
            creature->position = Position{0, 13.0f, 11.0f, Facing::south};
            trainers[entry - 1300] = tw.world().add_creature(std::move(creature)).guid();
        }
        tw.tick();  // nodes spawn on the first update
    }

    Professions& impl() { return *static_cast<Professions*>(professions); }
    ProfessionState& state() { return impl().state(*player); }

    std::uint8_t learn(std::uint32_t profession_id, std::optional<ObjectGuid> trainer = std::nullopt) {
        const ObjectGuid t = trainer.value_or(trainers[profession_id]);
        client.send(Opcode::CMSG_LEARN_PROFESSION, [&](ByteBuffer& b) {
            b.write_u64(t.raw);
            b.write_u32(profession_id);
        });
        tw.tick();
        auto reply = client.expect(Opcode::SMSG_LEARN_PROFESSION_RESULT);
        if (!reply) return 0xFF;
        return reply->payload.read_u8().value_or(0xFF);
    }

    // Sends CMSG_CRAFT and lets every unit finish; returns the result codes in order.
    std::vector<std::uint8_t> craft(std::uint32_t recipe_id, std::uint8_t count, std::chrono::milliseconds wait = std::chrono::seconds(120)) {
        client.send(Opcode::CMSG_CRAFT, [&](ByteBuffer& b) {
            b.write_u32(recipe_id);
            b.write_u8(count);
        });
        tw.tick();
        tw.advance(wait, std::chrono::milliseconds(100));
        return results(Opcode::SMSG_CRAFT_RESULT);
    }

    std::vector<std::uint8_t> results(Opcode opcode) {
        std::vector<std::uint8_t> codes;
        for (auto& packet : client.take_received()) {
            if (packet.opcode == opcode) codes.push_back(packet.payload.read_u8().value_or(0xFF));
        }
        return codes;
    }

    // The first active node of a type; the player is moved next to it.
    GatherNode* go_to_node(std::uint32_t node_type) {
        for (const auto& info : professions->gather_nodes(0)) {
            if (info.node_type != node_type) continue;
            player->position = Position{0, info.position.x + 1.0f, info.position.y, Facing::south};
            return impl().node(info.guid);
        }
        return nullptr;
    }

    std::uint8_t gather(const GatherNode& node) {
        client.send(Opcode::CMSG_GATHER, [&](ByteBuffer& b) { b.write_u64(node.guid().raw); });
        tw.tick();
        tw.advance(std::chrono::milliseconds(3100), std::chrono::milliseconds(100));
        auto codes = results(Opcode::SMSG_GATHER_RESULT);
        return codes.empty() ? 0xFF : codes.back();
    }

    tf::test::TestWorld tw;
    tf::test::FakeClient client;
    std::shared_ptr<FakeInventory> inventory;
    std::shared_ptr<FakeMoney> money;
    std::shared_ptr<FakeCombat> combat;
    std::shared_ptr<FakeVisibility> visibility;
    std::shared_ptr<FakeCreatures> creatures = std::make_shared<FakeCreatures>();
    Player* player = nullptr;
    IProfessions* professions = nullptr;
    std::map<std::uint32_t, ObjectGuid> trainers;  // by profession id
    std::vector<ProfessionSkillUp> skill_ups;
    std::vector<ItemCrafted> crafted;
    std::vector<ResourceGathered> gathered;
    std::vector<ObjectGuid> spawned, despawned;
};

constexpr std::uint8_t code(ProfessionResult v) { return static_cast<std::uint8_t>(v); }
constexpr std::uint8_t code(GatherResult v) { return static_cast<std::uint8_t>(v); }
constexpr std::uint8_t code(CraftResult v) { return static_cast<std::uint8_t>(v); }

}  // namespace tf::s13::test
