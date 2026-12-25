// Fakes of the systems combat talks to (03, 07, 09, 10, 17), plus helpers to
// build a TestWorld with system 05 and a fixed random seed.
#pragma once

#include "game/core/contracts/s03_stats.hpp"
#include "game/core/contracts/s05_combat.hpp"
#include "game/core/contracts/s07_death.hpp"
#include "game/core/contracts/s09_items.hpp"
#include "game/core/contracts/s10_inventory.hpp"
#include "game/core/contracts/s17_zones.hpp"
#include "tests/support/test_world.hpp"

#include <memory>
#include <unordered_map>
#include <vector>

namespace tf::s05::test {

class FakeStats final : public IUnitStats {
public:
    struct Unit {
        std::uint32_t health = 1000, max_health = 1000, armor = 0;
        UnitCombatChances chances{};
        DerivedStats derived{};
    };
    std::unordered_map<ObjectGuid, Unit, ObjectGuidHash> units;

    Unit& of(const Entity& e) { return units[e.guid()]; }
    const Unit& get(const Entity& e) const {
        static const Unit fallback{};
        auto it = units.find(e.guid());
        return it == units.end() ? fallback : it->second;
    }

    std::uint32_t health(const Entity& u) const override { return get(u).health; }
    std::uint32_t max_health(const Entity& u) const override { return get(u).max_health; }
    bool is_alive(const Entity& u) const override { return get(u).health > 0; }
    std::int32_t modify_health(Entity& u, std::int32_t delta) override {
        auto& unit = of(u);
        const auto before = static_cast<std::int64_t>(unit.health);
        const auto after = std::clamp<std::int64_t>(before + delta, 0, unit.max_health);
        unit.health = static_cast<std::uint32_t>(after);
        return static_cast<std::int32_t>(after - before);
    }
    void set_health(Entity& u, std::uint32_t value) override { of(u).health = value; }
    PowerType power_type(const Entity&) const override { return PowerType::none; }
    std::uint32_t power(const Entity&) const override { return 0; }
    std::uint32_t max_power(const Entity&) const override { return 0; }
    std::int32_t modify_power(Entity&, std::int32_t) override { return 0; }
    std::uint32_t stat(const Entity&, Stat) const override { return 0; }
    std::uint32_t armor(const Entity& u) const override { return get(u).armor; }
    void recalculate(Entity&) override {}
    UnitCombatChances combat_chances(const Entity& u) const override { return get(u).chances; }
    DerivedStats derived(const Entity& u) const override { return get(u).derived; }
};

class FakeItems final : public IItems {
public:
    std::unordered_map<std::uint32_t, ItemInfo> items;
    const ItemInfo* info(std::uint32_t id) const override {
        auto it = items.find(id);
        return it == items.end() ? nullptr : &it->second;
    }
    bool can_use(const Player&, std::uint32_t) const override { return true; }
    std::uint64_t next_item_guid() override { return ++next_; }

private:
    std::uint64_t next_ = 0;
};

class FakeInventory final : public IInventory {
public:
    std::unordered_map<std::uint8_t, std::uint32_t> equipped;  // same for every player
    bool can_store(const Player&, std::uint32_t, std::uint32_t) const override { return true; }
    AddItemResult add_item(Player&, std::uint32_t, std::uint32_t count, bool) override { return {true, count}; }
    bool remove_item(Player&, std::uint32_t, std::uint32_t) override { return true; }
    std::uint32_t count_item(const Player&, std::uint32_t) const override { return 0; }
    std::uint32_t free_slots(const Player&) const override { return 16; }
    std::uint32_t equipped_item(const Player&, std::uint8_t slot) const override {
        auto it = equipped.find(slot);
        return it == equipped.end() ? 0 : it->second;
    }
    float average_item_level(const Player&) const override { return 1.0f; }
};

class FakeZones final : public IZones {
public:
    bool pvp = true;
    const ZoneInfo* zone_at(const Position&) const override { return nullptr; }
    bool is_rest_area(const Position&) const override { return false; }
    bool pvp_allowed(const Player&, const Player&) const override { return pvp; }
    bool teleport(Player&, const Position&) override { return false; }
};

class FakeDeath final : public IDeath {
public:
    struct Kill {
        ObjectGuid player, killer;
    };
    std::vector<Kill> kills;
    void kill_player(Player& player, ObjectGuid killer) override { kills.push_back({player.guid(), killer}); }
    bool is_ghost(const Player&) const override { return false; }
    void resurrect(Player&, float) override {}
};

// A TestWorld with system 05 (fixed seed) and every fake above installed.
struct CombatFixture {
    tf::test::TestWorld tw{{"s05_combat"}, "Combat.RandomSeed = 7\n"};
    std::shared_ptr<FakeStats> stats = std::make_shared<FakeStats>();
    std::shared_ptr<FakeItems> items = std::make_shared<FakeItems>();
    std::shared_ptr<FakeInventory> inventory = std::make_shared<FakeInventory>();
    std::shared_ptr<FakeZones> zones = std::make_shared<FakeZones>();
    std::shared_ptr<FakeDeath> death = std::make_shared<FakeDeath>();

    CombatFixture() {
        auto& services = tw.world().services();
        services.provide<IUnitStats>(stats);
        services.provide<IItems>(items);
        services.provide<IInventory>(inventory);
        services.provide<IZones>(zones);
        services.provide<IDeath>(death);
    }

    ICombat& combat() { return *tw.world().services().get<ICombat>(); }

    Creature& spawn_creature(float x, float y, std::uint8_t level = 1, std::uint32_t health = 100000) {
        auto& world = tw.world();
        auto creature = std::make_unique<Creature>(ObjectGuid::make(GuidType::creature, world.next_counter(GuidType::creature)));
        creature->entry = 42;
        creature->level = level;
        creature->position = {0, x, y, Facing::west};  // facing the players at x = 0
        creature->radius = 0.35f;
        Creature& ref = world.add_creature(std::move(creature));
        auto& unit = stats->of(ref);
        unit.health = unit.max_health = health;
        unit.chances = {.crit_pct = 0, .dodge_pct = 0, .parry_pct = 0};
        return ref;
    }

    // A player that never misses nor crits, so every swing is a normal hit.
    Player& spawn_player(tf::test::FakeClient& client, const char* name, float x = 0.0f, std::uint8_t level = 1,
                         Faction faction = Faction::seal) {
        Player& p = tw.spawn_player(client, {.name = name, .level = level, .faction = faction, .position = {0, x, 0.0f, Facing::east}});
        p.radius = 0.35f;
        auto& unit = stats->of(p);
        unit.chances = {.crit_pct = 0, .hit_pct = 5, .dodge_pct = 0, .parry_pct = 0};
        return p;
    }

    void give_weapon(std::uint8_t slot, std::uint32_t min, std::uint32_t max, std::uint32_t speed_ms) {
        ItemInfo info;
        info.id = 1000 + slot;
        info.damage_min = min;
        info.damage_max = max;
        info.weapon_speed_ms = speed_ms;
        items->items[info.id] = info;
        inventory->equipped[slot] = info.id;
    }
};

}  // namespace tf::s05::test
