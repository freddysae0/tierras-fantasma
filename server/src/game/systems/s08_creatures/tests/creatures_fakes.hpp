// Fakes of the systems 08 talks to (03 stats, 05 combat, 07 death, 22 terrain)
// and small helpers for the tests of system 08.
#pragma once

#include "game/core/contracts/s03_stats.hpp"
#include "game/core/contracts/s05_combat.hpp"
#include "game/core/contracts/s07_death.hpp"
#include "game/core/contracts/s08_creatures.hpp"
#include "game/core/contracts/s22_terrain.hpp"
#include "game/systems/s08_creatures/creatures.hpp"
#include "tests/support/test_world.hpp"

#include <algorithm>
#include <cmath>
#include <functional>
#include <map>
#include <memory>
#include <set>
#include <unordered_map>
#include <vector>

namespace tf::s08::test {

class FakeStats final : public IUnitStats {
public:
    struct Unit { std::uint32_t health = 100, max = 100; std::uint8_t rank = 0, level = 0; float health_mod = 1.0f; };
    std::unordered_map<std::uint64_t, Unit> units;
    int init_calls = 0;

    Unit& unit(const Entity& e) { return units[e.guid().raw]; }
    const Unit& unit(const Entity& e) const {
        static const Unit full;
        auto it = units.find(e.guid().raw);
        return it == units.end() ? full : it->second;
    }

    std::uint32_t health(const Entity& u) const override { return unit(u).health; }
    std::uint32_t max_health(const Entity& u) const override { return unit(u).max; }
    bool is_alive(const Entity& u) const override { return unit(u).health > 0; }
    std::int32_t modify_health(Entity& u, std::int32_t delta) override {
        auto& x = unit(u);
        const auto before = static_cast<std::int32_t>(x.health);
        x.health = static_cast<std::uint32_t>(std::clamp<std::int32_t>(before + delta, 0, static_cast<std::int32_t>(x.max)));
        return static_cast<std::int32_t>(x.health) - before;
    }
    void set_health(Entity& u, std::uint32_t value) override { unit(u).health = std::min(value, unit(u).max); }
    PowerType power_type(const Entity&) const override { return PowerType::none; }
    std::uint32_t power(const Entity&) const override { return 0; }
    std::uint32_t max_power(const Entity&) const override { return 0; }
    std::int32_t modify_power(Entity&, std::int32_t) override { return 0; }
    std::uint32_t stat(const Entity&, Stat) const override { return 0; }
    std::uint32_t armor(const Entity&) const override { return 0; }
    void recalculate(Entity&) override {}
    void init_creature(Creature& creature, std::uint8_t level, std::uint8_t rank, const CreatureStatMods& mods) override {
        ++init_calls;
        auto& x = unit(creature);
        x.rank = rank;
        x.level = level;
        x.health_mod = mods.health_mod;
        x.max = 100u * (rank == 1 ? 3u : 1u);
        x.health = x.max;
    }
};

class FakeCombat final : public ICombat {
public:
    std::unordered_map<std::uint64_t, std::map<std::uint64_t, float>> threat;  // creature -> source -> threat
    std::unordered_map<std::uint64_t, std::uint64_t> attacking;             // attacker -> victim
    std::set<std::uint64_t> cleared;
    bool allow_attack = true;     // can_attack
    bool allow_ranged = false;    // start_attack(ranged = true)

    struct Hit { ObjectGuid attacker, victim; std::uint32_t amount; DamageSchool school; std::uint32_t spell_id; };
    std::vector<Hit> hits;  // what deal_damage was asked to do; nobody loses health

    std::uint32_t deal_damage(Entity& attacker, Entity& victim, std::uint32_t amount, DamageSchool school,
                              std::uint32_t spell_id, bool, bool) override {
        hits.push_back({attacker.guid(), victim.guid(), amount, school, spell_id});
        return amount;
    }
    std::uint32_t heal(Entity&, Entity&, std::uint32_t amount, std::uint32_t) override { return amount; }
    bool in_combat(const Entity& unit) const override { return threat.contains(unit.guid().raw); }
    bool can_attack(const Entity&, const Entity&) const override { return allow_attack; }
    void add_threat(Entity& creature, const Entity& source, float amount) override {
        threat[creature.guid().raw][source.guid().raw] += amount;
    }
    std::vector<ObjectGuid> threat_list(const Entity& creature) const override {
        std::vector<ObjectGuid> out;
        if (auto it = threat.find(creature.guid().raw); it != threat.end()) {
            for (const auto& [source, amount] : it->second) out.push_back(ObjectGuid{source});
        }
        return out;
    }
    ObjectGuid top_threat(const Entity& creature) const override {
        auto it = threat.find(creature.guid().raw);
        if (it == threat.end() || it->second.empty()) return {};
        auto best = std::max_element(it->second.begin(), it->second.end(),
                                     [](const auto& a, const auto& b) { return a.second < b.second; });
        return ObjectGuid{best->first};
    }
    bool start_attack(Entity& attacker, Entity& victim, bool ranged) override {
        if (ranged && !allow_ranged) return false;
        attacking[attacker.guid().raw] = victim.guid().raw;
        return true;
    }
    void stop_attack(Entity& attacker) override { attacking.erase(attacker.guid().raw); }
    ObjectGuid victim_of(const Entity& attacker) const override {
        auto it = attacking.find(attacker.guid().raw);
        return it == attacking.end() ? ObjectGuid{} : ObjectGuid{it->second};
    }
    void clear_threat(Entity& creature) override {
        threat.erase(creature.guid().raw);
        cleared.insert(creature.guid().raw);
    }
    void remove_threat(Entity& creature, ObjectGuid source) override {
        auto it = threat.find(creature.guid().raw);
        if (it != threat.end()) it->second.erase(source.raw);
    }
};

class FakeDeath final : public IDeath {
public:
    std::set<std::uint64_t> ghosts;
    void kill_player(Player&, ObjectGuid) override {}
    bool is_ghost(const Player& player) const override { return ghosts.contains(player.guid().raw); }
    void resurrect(Player&, float) override {}
};

// Walkable everywhere except where `blocked` says, with points of interest
// and one region of a fixed level.
class FakeTerrain final : public ITerrain {
public:
    std::function<bool(float, float)> blocked = [](float, float) { return false; };
    std::function<bool(float, float)> water = [](float, float) { return false; };  // shallow: walkable
    std::vector<PointOfInterest> pois;
    std::uint8_t region_level = 0;  // 0 = no region info
    std::uint64_t world_seed = 42;
    std::map<std::string, Position> marks;  // "place/mark"

    TerrainInfo at(std::uint32_t, float x, float y) const override {
        TerrainInfo info;
        info.walkable = !blocked(x, y);
        info.region_id = 1;
        return info;
    }
    bool is_walkable(std::uint32_t, float x, float y) const override { return !blocked(x, y); }
    bool is_dry_land(std::uint32_t, float x, float y) const override { return !blocked(x, y) && !water(x, y); }
    std::optional<Position> mark(std::string_view place, std::string_view mark, std::uint32_t) const override {
        auto it = marks.find(std::string(place) + "/" + std::string(mark));
        return it == marks.end() ? std::nullopt : std::optional(it->second);
    }
    std::uint64_t seed(std::uint32_t) const override { return world_seed; }
    std::vector<PointOfInterest> points_of_interest(std::uint32_t, PoiKind kind) const override {
        std::vector<PointOfInterest> out;
        for (const auto& poi : pois) if (poi.kind == kind) out.push_back(poi);
        return out;
    }
    std::optional<PointOfInterest> nearest_poi(std::uint32_t, PoiKind kind, float x, float y, Faction) const override {
        std::optional<PointOfInterest> best;
        for (const auto& poi : pois) {
            if (poi.kind != kind) continue;
            if (!best || std::hypot(poi.x - x, poi.y - y) < std::hypot(best->x - x, best->y - y)) best = poi;
        }
        return best;
    }
    std::optional<RegionInfo> region(std::uint32_t map_id, std::uint32_t region_id) const override {
        if (region_level == 0) return std::nullopt;
        RegionInfo info;
        info.region_id = region_id;
        info.map_id = map_id;
        info.level = region_level;
        info.land = true;
        return info;
    }
    std::optional<Position> find_walkable_near(std::uint32_t map_id, float x, float y, float max_radius) const override {
        for (float r = 0.5f; r <= max_radius; r += 0.5f) {
            for (int a = 0; a < 16; ++a) {
                const float px = x + r * std::cos(a * 0.3927f), py = y + r * std::sin(a * 0.3927f);
                if (!blocked(px, py) && !water(px, py)) return Position{map_id, px, py, Facing::south};
            }
        }
        return std::nullopt;
    }
};

// A TestWorld with system 08 and every fake already provided.
struct Fixture {
    tf::test::TestWorld tw;
    std::shared_ptr<FakeStats> stats = std::make_shared<FakeStats>();
    std::shared_ptr<FakeCombat> combat = std::make_shared<FakeCombat>();
    std::shared_ptr<FakeDeath> death = std::make_shared<FakeDeath>();
    std::shared_ptr<FakeTerrain> terrain = std::make_shared<FakeTerrain>();

    explicit Fixture(std::string config = "") : tw({"s08_creatures"}, std::move(config)) {
        tw.world().services().provide<IUnitStats>(stats);
        tw.world().services().provide<ICombat>(combat);
        tw.world().services().provide<IDeath>(death);
        tw.world().services().provide<ITerrain>(terrain);
    }

    CreaturesService& service() { return *static_cast<CreaturesService*>(tw.world().services().get<ICreatures>()); }
    Creature& spawn(std::uint32_t entry, float x, float y, std::uint8_t level = 0) {
        Creature* c = service().spawn(entry, Position{0, x, y, Facing::south});
        if (level != 0) c->level = level;
        return *c;
    }
    CreatureState& state(Creature& c) { return *c.get<CreatureState>(); }
    void move(Entity& e, float x, float y) { e.position.x = x; e.position.y = y; }
};

}  // namespace tf::s08::test
