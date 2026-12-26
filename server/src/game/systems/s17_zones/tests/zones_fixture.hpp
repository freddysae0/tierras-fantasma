// Fakes of the systems 17 calls (08 creatures, 11 money, 22 terrain, 05
// combat) and a small world with s17_zones installed.
#pragma once

#include "common/byte_buffer.hpp"
#include "common/packet.hpp"
#include "game/core/contracts/s05_combat.hpp"
#include "game/core/contracts/s08_creatures.hpp"
#include "game/core/contracts/s11_money.hpp"
#include "game/core/contracts/s17_zones.hpp"
#include "game/core/contracts/s22_terrain.hpp"
#include "game/core/game_events.hpp"
#include "game/systems/s17_zones/zones.hpp"
#include "game/world.hpp"
#include "tests/support/test_world.hpp"
#include "tests/tf_test.hpp"

#include <cmath>
#include <map>
#include <memory>
#include <set>
#include <vector>

namespace tf::test::s17 {

inline Position pos(float x, float y, std::uint32_t map_id = 0) {
    Position p;
    p.map_id = map_id;
    p.x = x;
    p.y = y;
    return p;
}

// NPCs with flags; can_interact = has the flag and within 4 tiles (08's rule, simplified).
class FakeCreatures final : public ICreatures {
public:
    std::map<std::uint64_t, std::uint32_t> flags;
    const CreatureInfo* info(std::uint32_t) const override { return nullptr; }
    Creature* spawn(std::uint32_t, const Position&) override { return nullptr; }
    void despawn(ObjectGuid) override {}
    bool has_npc_flag(const Creature& creature, NpcFlag flag) const override {
        auto it = flags.find(creature.guid().raw);
        return it != flags.end() && (it->second & static_cast<std::uint32_t>(flag)) != 0;
    }
    bool can_interact(const Player& player, const Creature& npc, NpcFlag flag) const override {
        return has_npc_flag(npc, flag) && player.position.map_id == npc.position.map_id &&
               std::hypot(player.position.x - npc.position.x, player.position.y - npc.position.y) <= 4.0f;
    }
};

class FakeMoney final : public IMoney {
public:
    std::map<std::uint64_t, std::uint64_t> wallet;
    std::uint64_t money(const Player& player) const override {
        auto it = wallet.find(player.guid().raw);
        return it == wallet.end() ? 0 : it->second;
    }
    bool modify_money(Player& player, std::int64_t delta, MoneyReason) override {
        const auto current = static_cast<std::int64_t>(money(player));
        if (current + delta < 0) return false;
        wallet[player.guid().raw] = static_cast<std::uint64_t>(current + delta);
        return true;
    }
};

class FakeCombat final : public ICombat {
public:
    std::set<std::uint64_t> fighting;
    std::uint32_t deal_damage(Entity&, Entity&, std::uint32_t amount, DamageSchool, std::uint32_t, bool, bool) override {
        return amount;
    }
    std::uint32_t heal(Entity&, Entity&, std::uint32_t amount, std::uint32_t) override { return amount; }
    bool in_combat(const Entity& unit) const override { return fighting.contains(unit.guid().raw); }
    bool can_attack(const Entity&, const Entity&) const override { return true; }
    void add_threat(Entity&, const Entity&, float) override {}
    ObjectGuid top_threat(const Entity&) const override { return {}; }
};

// A tiny generated world: regions are vertical strips of 100 tiles
// (region = 1 + x / 100), with a faction by strip and two points of interest.
class FakeTerrain final : public ITerrain {
public:
    std::vector<PointOfInterest> pois;
    std::map<std::string, Position> marks;  // "port_a/pier_1"
    float place_radius = 40.0f;             // around the pois with a key
    std::optional<PointOfInterest> place(std::string_view key) const override {
        for (const auto& p : pois) {
            if (p.key == key) return p;
        }
        return std::nullopt;
    }
    std::optional<PointOfInterest> place_at(std::uint32_t map_id, float x, float y, float) const override {
        for (const auto& p : pois) {
            if (!p.key.empty() && p.map_id == map_id && std::hypot(p.x - x, p.y - y) <= place_radius) return p;
        }
        return std::nullopt;
    }
    std::optional<Position> mark(std::string_view key, std::string_view name, std::uint32_t) const override {
        const auto it = marks.find(std::string(key) + "/" + std::string(name));
        return it == marks.end() ? std::nullopt : std::optional(it->second);
    }
    TerrainInfo at(std::uint32_t, float x, float) const override {
        TerrainInfo info;
        info.region_id = x < 0 ? 0 : 1 + static_cast<std::uint32_t>(x / 100.0f);
        return info;
    }
    bool is_walkable(std::uint32_t, float, float) const override { return true; }
    std::uint64_t seed(std::uint32_t) const override { return 7; }
    std::vector<PointOfInterest> points_of_interest(std::uint32_t map_id, PoiKind kind) const override {
        std::vector<PointOfInterest> out;
        for (const auto& p : pois) {
            if (p.map_id == map_id && p.kind == kind) out.push_back(p);
        }
        return out;
    }
    std::optional<PointOfInterest> start_location(std::uint8_t race_id) const override {
        for (const auto& p : pois) {
            if (p.kind == PoiKind::start_location && p.race_id == race_id) return p;
        }
        return std::nullopt;
    }
    std::optional<RegionInfo> region(std::uint32_t map_id, std::uint32_t region_id) const override {
        if (region_id == 0 || region_id > 10) return std::nullopt;
        RegionInfo r;
        r.region_id = region_id;
        r.map_id = map_id;
        r.level = static_cast<std::uint8_t>(region_id * 3);
        r.faction = region_id <= 3 ? Faction::seal : region_id >= 8 ? Faction::veil : Faction::none;
        r.land = true;
        return r;
    }
};

struct ZonesWorld {
    TestWorld tw{{"s17_zones"}};
    std::shared_ptr<FakeCreatures> creatures = std::make_shared<FakeCreatures>();
    std::shared_ptr<FakeMoney> money = std::make_shared<FakeMoney>();
    std::shared_ptr<FakeCombat> combat = std::make_shared<FakeCombat>();

    ZonesWorld() {
        tw.world().services().provide<ICreatures>(creatures);
        tw.world().services().provide<IMoney>(money);
        tw.world().services().provide<ICombat>(combat);
    }

    zones::Zones& zones() { return *static_cast<zones::Zones*>(tw.world().services().get<IZones>()); }

    Creature& npc(const Position& at, NpcFlag flag) {
        auto guid = ObjectGuid::make(GuidType::creature, tw.world().next_counter(GuidType::creature));
        auto creature = std::make_unique<Creature>(guid);
        creature->position = at;
        creatures->flags[guid.raw] = static_cast<std::uint32_t>(flag);
        return tw.world().add_creature(std::move(creature));
    }

    Player& player(FakeClient& client, const char* name, const Position& at, std::uint8_t level = 1,
                   Faction faction = Faction::seal, std::uint8_t race = 1) {
        PlayerSpec spec;
        spec.name = name;
        spec.position = at;
        spec.level = level;
        spec.faction = faction;
        spec.race_id = race;
        return tw.spawn_player(client, spec);
    }
};

// Reads a received packet.
inline ByteBuffer body(const Packet& packet) { return ByteBuffer(std::span(packet.payload.data())); }

}  // namespace tf::test::s17
