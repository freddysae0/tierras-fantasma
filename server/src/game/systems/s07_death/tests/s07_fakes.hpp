// Fakes of the systems 07 talks to, and a fixture with a world that has only
// s07_death installed, its own graveyards and these fakes provided.
#pragma once

#include "game/core/contracts/s03_stats.hpp"
#include "game/core/contracts/s05_combat.hpp"
#include "game/core/contracts/s06_spells.hpp"
#include "game/core/contracts/s07_death.hpp"
#include "game/core/contracts/s08_creatures.hpp"
#include "game/core/contracts/s09_items.hpp"
#include "game/core/contracts/s22_terrain.hpp"
#include "tests/support/temp_dir.hpp"
#include "tests/support/test_world.hpp"

#include <filesystem>
#include <fstream>
#include <map>
#include <optional>
#include <vector>

namespace tf::test::s07 {

// Health 100 and mana 200 for everyone, stored per guid.
class FakeStats final : public IUnitStats {
public:
    std::map<std::uint64_t, std::uint32_t> health_of, power_of;
    PowerType type = PowerType::mana;

    std::uint32_t health(const Entity& u) const override { return find(health_of, u, 100); }
    std::uint32_t max_health(const Entity&) const override { return 100; }
    bool is_alive(const Entity& u) const override { return health(u) > 0; }
    std::int32_t modify_health(Entity& u, std::int32_t delta) override {
        set_health(u, static_cast<std::uint32_t>(std::max<std::int64_t>(0, health(u) + delta)));
        return delta;
    }
    void set_health(Entity& u, std::uint32_t value) override { health_of[u.guid().raw] = std::min(value, 100u); }
    PowerType power_type(const Entity&) const override { return type; }
    std::uint32_t power(const Entity& u) const override { return find(power_of, u, 200); }
    std::uint32_t max_power(const Entity&) const override { return 200; }
    std::int32_t modify_power(Entity& u, std::int32_t delta) override {
        power_of[u.guid().raw] = static_cast<std::uint32_t>(std::max<std::int64_t>(0, power(u) + delta));
        return delta;
    }
    std::uint32_t stat(const Entity&, Stat) const override { return 100; }
    std::uint32_t armor(const Entity&) const override { return 0; }
    void recalculate(Entity&) override {}

private:
    static std::uint32_t find(const std::map<std::uint64_t, std::uint32_t>& m, const Entity& u, std::uint32_t fallback) {
        auto it = m.find(u.guid().raw);
        return it == m.end() ? fallback : it->second;
    }
};

class FakeItems final : public IItems {
public:
    std::vector<ObjectGuid> death_losses;  // killer of each death loss call
    int spirit_healer_losses = 0;

    const ItemInfo* info(std::uint32_t) const override { return nullptr; }
    bool can_use(const Player&, std::uint32_t) const override { return true; }
    std::uint64_t next_item_guid() override { return 1; }
    void apply_death_durability_loss(Player&, ObjectGuid killer) override { death_losses.push_back(killer); }
    void apply_spirit_healer_durability_loss(Player&) override { ++spirit_healer_losses; }
};

class FakeCombat final : public ICombat {
public:
    int stopped = 0;
    std::uint32_t deal_damage(Entity&, Entity&, std::uint32_t amount, DamageSchool, std::uint32_t, bool, bool) override { return amount; }
    std::uint32_t heal(Entity&, Entity&, std::uint32_t amount, std::uint32_t) override { return amount; }
    bool in_combat(const Entity&) const override { return false; }
    bool can_attack(const Entity&, const Entity&) const override { return true; }
    void add_threat(Entity&, const Entity&, float) override {}
    ObjectGuid top_threat(const Entity&) const override { return {}; }
    void stop_combat(Entity&) override { ++stopped; }
};

class FakeSpells final : public ISpells {
public:
    int auras_removed_on_death = 0;
    std::vector<std::pair<std::uint32_t, std::uint32_t>> applied;  // spell, duration
    bool cast(Entity&, std::uint32_t, ObjectGuid) override { return true; }
    bool apply_aura(Entity&, std::uint32_t spell, ObjectGuid, std::uint32_t duration) override {
        applied.emplace_back(spell, duration);
        return true;
    }
    void remove_aura(Entity&, std::uint32_t) override {}
    bool has_aura(const Entity&, std::uint32_t) const override { return false; }
    bool knows_spell(const Player&, std::uint32_t) const override { return false; }
    void learn_spell(Player&, std::uint32_t) override {}
    std::int32_t aura_stat_modifier(const Entity&, std::uint8_t) const override { return 0; }
    void remove_auras_on_death(Entity&) override { ++auras_removed_on_death; }
};

// Walkable everywhere except x in [wall_from, wall_to]; optional generated graveyard.
class FakeTerrain final : public ITerrain {
public:
    float wall_from = 1e9f, wall_to = 1e9f;
    std::optional<PointOfInterest> graveyard;
    TerrainInfo at(std::uint32_t, float, float) const override { return {}; }
    bool is_walkable(std::uint32_t, float x, float) const override { return x < wall_from || x > wall_to; }
    std::uint64_t seed(std::uint32_t) const override { return 0; }
    std::optional<PointOfInterest> nearest_poi(std::uint32_t, PoiKind, float, float, Faction faction) const override {
        if (graveyard && (graveyard->faction == Faction::none || graveyard->faction == faction)) return graveyard;
        return std::nullopt;
    }
};

// Graveyards of the fixture (map 0): neutral at (0, 40), Sello at (-50, 0), Velo at (20, 0).
inline std::string fixture_data_dir() {
    static const std::string dir = [] {
        const auto root = temp_dir("s07_data");
        std::filesystem::create_directories(root / "s07_death");
        std::filesystem::copy_file(std::filesystem::path(TF_DATA_DIR) / "s07_death" / "death_config.json",
                                   root / "s07_death" / "death_config.json");
        std::ofstream(root / "s07_death" / "graveyards.json") << R"({"graveyards": [
            {"id": 1, "name": "Neutral", "map_id": 0, "x": 0.0, "y": 40.0, "faction": "none"},
            {"id": 2, "name": "Sello", "map_id": 0, "x": -50.0, "y": 0.0, "faction": "seal"},
            {"id": 3, "name": "Velo", "map_id": 0, "x": 20.0, "y": 0.0, "faction": "veil"}
        ]})";
        return root.generic_string();
    }();
    return dir;
}

struct Fixture {
    TestWorld tw{{"s07_death"}, "World.DataDir = " + fixture_data_dir() + "\n"};
    std::shared_ptr<FakeStats> stats = std::make_shared<FakeStats>();
    std::shared_ptr<FakeItems> items = std::make_shared<FakeItems>();
    std::shared_ptr<FakeCombat> combat = std::make_shared<FakeCombat>();
    std::shared_ptr<FakeSpells> spells = std::make_shared<FakeSpells>();
    std::shared_ptr<FakeTerrain> terrain = std::make_shared<FakeTerrain>();

    Fixture() {
        auto& services = tw.world().services();
        services.provide<IUnitStats>(stats);
        services.provide<IItems>(items);
        services.provide<ICombat>(combat);
        services.provide<ISpells>(spells);
        services.provide<ITerrain>(terrain);
    }

    IDeath& death() { return *tw.world().services().get<IDeath>(); }

    Player& spawn(FakeClient& client, const std::string& name, Faction faction = Faction::seal, float x = 0, float y = 0,
                  std::uint8_t level = 20) {
        return tw.spawn_player(client, {.name = name, .level = level, .faction = faction, .position = {0, x, y}});
    }

    Creature& creature_at(float x, float y, std::uint32_t entry = 1) {
        auto c = std::make_unique<Creature>(ObjectGuid::make(GuidType::creature, tw.world().next_counter(GuidType::creature)));
        c->entry = entry;
        c->position = {0, x, y};
        return tw.world().add_creature(std::move(c));
    }
};

// Reads the first u8 of a packet (enums such as DeathActionError).
inline std::uint8_t first_u8(const Packet& packet) {
    ByteBuffer copy(std::span(packet.payload.data()));
    return copy.read_u8().value_or(0xFF);
}

inline std::optional<std::uint8_t> failure(FakeClient& client) {
    auto packet = client.expect(Opcode::SMSG_DEATH_ACTION_FAILED);
    if (!packet) return std::nullopt;
    return first_u8(*packet);
}

inline std::uint8_t err(DeathActionError e) { return static_cast<std::uint8_t>(e); }

}  // namespace tf::test::s07
