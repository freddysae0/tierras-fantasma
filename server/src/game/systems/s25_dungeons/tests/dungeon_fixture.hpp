// The whole server with the test dungeon (server/data/s25_dungeons/test) and two
// doubles for what other systems of odd/tasks/juego-completo.md still have to
// bring: the places of the continent (22) and the creatures placed by request
// (08). They pass everything else on to the real ones.
#pragma once

#include "common/packet.hpp"
#include "game/core/contracts/s03_stats.hpp"
#include "game/core/contracts/s05_combat.hpp"
#include "game/core/contracts/s07_death.hpp"
#include "game/core/contracts/s08_creatures.hpp"
#include "game/core/contracts/s15_social.hpp"
#include "game/core/contracts/s21_visibility.hpp"
#include "game/core/contracts/s22_terrain.hpp"
#include "game/core/contracts/s25_dungeons.hpp"
#include "game/core/game_events.hpp"
#include "game/world.hpp"
#include "tests/support/test_world.hpp"
#include "tests/tf_test.hpp"

#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace tf::s25::test {

constexpr std::uint32_t kDungeon = 64;
constexpr std::uint32_t kFirstMap = 64'000;

class PlacesTerrain final : public ITerrain {
public:
    explicit PlacesTerrain(ITerrain& real) : real_(real) {}
    std::map<std::string, PointOfInterest, std::less<>> places;

    std::optional<PointOfInterest> place(std::string_view key) const override {
        const auto it = places.find(key);
        return it == places.end() ? std::nullopt : std::optional(it->second);
    }

    TerrainInfo at(std::uint32_t m, float x, float y) const override { return real_.at(m, x, y); }
    bool is_walkable(std::uint32_t m, float x, float y) const override { return real_.is_walkable(m, x, y); }
    bool is_swim_tile(std::uint32_t m, float x, float y) const override { return real_.is_swim_tile(m, x, y); }
    bool is_dry_land(std::uint32_t m, float x, float y) const override { return real_.is_dry_land(m, x, y); }
    std::uint64_t seed(std::uint32_t m) const override { return real_.seed(m); }
    std::vector<PointOfInterest> points_of_interest(std::uint32_t m, PoiKind k) const override { return real_.points_of_interest(m, k); }
    std::optional<PointOfInterest> start_location(std::uint8_t race) const override { return real_.start_location(race); }
    std::optional<PointOfInterest> nearest_poi(std::uint32_t m, PoiKind k, float x, float y, Faction f) const override {
        return real_.nearest_poi(m, k, x, y, f);
    }
    std::optional<RegionInfo> region(std::uint32_t m, std::uint32_t r) const override { return real_.region(m, r); }
    std::vector<RegionInfo> regions(std::uint32_t m) const override { return real_.regions(m); }
    std::optional<Position> find_walkable_near(std::uint32_t m, float x, float y, float r) const override {
        return real_.find_walkable_near(m, x, y, r);
    }
    std::optional<Position> mark(std::string_view p, std::string_view k, std::uint32_t m) const override { return real_.mark(p, k, m); }
    std::shared_ptr<const StaticMap> load_static_map(std::string_view p, std::string& e) override { return real_.load_static_map(p, e); }
    bool add_static_map(std::uint32_t m, std::shared_ptr<const StaticMap> s) override { return real_.add_static_map(m, std::move(s)); }
    void remove_static_map(std::uint32_t m) override { real_.remove_static_map(m); }
    const StaticMap* static_map(std::uint32_t m) const override { return real_.static_map(m); }
    std::shared_ptr<const StaticMap> repaint_static_map(const StaticMap& s, const std::vector<CornerPaint>& p) const override {
        return real_.repaint_static_map(s, p);
    }
    bool replace_static_map(std::uint32_t m, std::shared_ptr<const StaticMap> s) override {
        return real_.replace_static_map(m, std::move(s));
    }

private:
    ITerrain& real_;
};

class PlacedCreatures final : public ICreatures {
public:
    PlacedCreatures(World& world, ICreatures& real) : world_(world), real_(real) {}

    Creature* spawn_at(const SpawnRequest& request) override {
        Creature* creature = real_.spawn(request.entry, request.position);
        if (creature && request.level != 0) {
            const auto* info = real_.info(request.entry);
            world_.services().get<IUnitStats>()->init_creature(*creature, request.level, info->rank);
        }
        return creature;
    }
    void despawn_map(std::uint32_t map_id) override {
        std::vector<ObjectGuid> gone;
        world_.for_each_creature([&](Creature& c) {
            if (c.position.map_id == map_id) gone.push_back(c.guid());
        });
        for (const auto guid : gone) real_.despawn(guid);
    }
    bool in_combat(const Creature& c) const override {
        const auto* combat = world_.services().get<ICombat>();
        return combat->in_combat(c) && !combat->top_threat(c).empty() && !real_.is_evading(c) && !real_.is_corpse(c.guid());
    }

    const CreatureInfo* info(std::uint32_t entry) const override { return real_.info(entry); }
    Creature* spawn(std::uint32_t entry, const Position& at) override { return real_.spawn(entry, at); }
    void despawn(ObjectGuid guid) override { real_.despawn(guid); }
    bool has_npc_flag(const Creature& c, NpcFlag f) const override { return real_.has_npc_flag(c, f); }
    CreatureAttack attack_info(const Creature& c) const override { return real_.attack_info(c); }
    bool is_evading(const Creature& c) const override { return real_.is_evading(c); }
    bool can_interact(const Player& p, const Creature& c, NpcFlag f) const override { return real_.can_interact(p, c, f); }
    void corpse_looted(ObjectGuid guid) override { real_.corpse_looted(guid); }
    bool is_corpse(ObjectGuid guid) const override { return real_.is_corpse(guid); }

private:
    World& world_;
    ICreatures& real_;
};

struct Hero {
    tf::test::FakeClient client;
    ObjectGuid guid;
};

struct StateMessage {
    std::uint32_t dungeon_id = 0;
    int group_size = 0;
    std::vector<bool> killed;
};

struct DungeonWorld {
    tf::test::TestWorld tw;
    PlacesTerrain* terrain = nullptr;
    int heroes = 0;

    explicit DungeonWorld(const std::string& config = "")
        : tw({"*"}, "Dungeons.Folder = s25_dungeons/test\nCharacters.EnumIntervalMs = 0\n" + config) {
        TF_CHECK(tw.installed_ok());
        auto& services = world().services();
        auto places = std::make_shared<PlacesTerrain>(*services.get<ITerrain>());
        terrain = places.get();
        add_place("test_seal", 1, Faction::seal);
        add_place("test_veil", 5, Faction::veil);
        services.provide<ITerrain>(places);
        services.provide<ICreatures>(std::make_shared<PlacedCreatures>(world(), *services.get<ICreatures>()));
        tw.tick();
    }

    World& world() { return tw.world(); }
    template <class T>
    T& service() { return *world().services().get<T>(); }

    void add_place(const std::string& key, std::uint8_t race, Faction faction) {
        auto poi = *terrain->start_location(race);
        poi.kind = PoiKind::dungeon;
        poi.key = key;
        poi.faction = faction;
        terrain->places[key] = poi;
    }
    Position entrance(Faction faction = Faction::seal) {
        const auto& poi = terrain->places.at(faction == Faction::seal ? "test_seal" : "test_veil");
        return {poi.map_id, poi.x, poi.y, Facing::south};
    }

    // A character of level 12 at the entrance of its faction.
    Hero hero(Faction faction = Faction::seal, std::uint8_t level = 12) {
        Hero hero{tw.connect(), {}};
        tf::test::PlayerSpec spec;
        spec.name = "Heroe" + std::string(1, static_cast<char>('a' + heroes++));
        spec.race_id = faction == Faction::seal ? 1 : 5;
        spec.level = level;
        spec.faction = faction;
        spec.account_id = static_cast<std::uint32_t>(100 + heroes);
        spec.position = entrance(faction);
        hero.guid = tw.spawn_player(hero.client, spec).guid();
        world().events().publish(PlayerEnteredWorld{hero.guid, false});
        tw.advance(std::chrono::milliseconds(500));
        return hero;
    }
    // A long time with the client still there: without its ping, 23 closes the session.
    void wait(Hero& hero, std::chrono::minutes total) {
        for (std::chrono::seconds done{0}; done < total; done += std::chrono::seconds(10)) {
            hero.client.send(Opcode::CMSG_PING, [](ByteBuffer& b) { b.write_u32(1); });
            tw.advance(std::chrono::seconds(10), std::chrono::milliseconds(500));
            hero.client.take_received();
        }
    }
    Player& player(const Hero& hero) { return *world().find_player(hero.guid); }

    void group(Hero& leader, Hero& other) {
        leader.client.send(Opcode::CMSG_GROUP_INVITE, [&](ByteBuffer& b) { b.write_string(player(other).name); });
        tw.tick();
        other.client.send(Opcode::CMSG_GROUP_ACCEPT);
        tw.tick();
        TF_CHECK(service<ISocial>().group_id(player(leader)) != 0);
        TF_CHECK_EQ(service<ISocial>().group_id(player(leader)), service<ISocial>().group_id(player(other)));
    }

    DungeonResult result(Hero& hero) {
        auto packet = hero.client.expect(Opcode::SMSG_DUNGEON_RESULT);
        TF_CHECK(packet.has_value());
        if (!packet) return DungeonResult::DUNGEON_NOT_AVAILABLE;
        packet->payload.read_u32();
        return static_cast<DungeonResult>(packet->payload.read_u8().value_or(255));
    }
    DungeonResult enter(Hero& hero, std::uint32_t dungeon = kDungeon) {
        hero.client.take_received();
        hero.client.send(Opcode::CMSG_DUNGEON_ENTER, [&](ByteBuffer& b) { b.write_u32(dungeon); });
        tw.tick();
        return result(hero);
    }
    DungeonResult leave(Hero& hero) {
        hero.client.take_received();
        hero.client.send(Opcode::CMSG_DUNGEON_LEAVE);
        tw.tick();
        return result(hero);
    }
    DungeonResult reset(Hero& hero) {
        hero.client.take_received();
        hero.client.send(Opcode::CMSG_DUNGEON_RESET, [&](ByteBuffer& b) { b.write_u32(kDungeon); });
        tw.tick();
        return result(hero);
    }
    std::optional<StateMessage> state(Hero& hero) {
        std::optional<StateMessage> last;
        while (auto packet = hero.client.expect(Opcode::SMSG_DUNGEON_STATE)) {
            StateMessage out;
            out.dungeon_id = packet->payload.read_u32().value_or(0);
            packet->payload.read_string();
            out.group_size = packet->payload.read_u8().value_or(0);
            const auto count = packet->payload.read_u8().value_or(0);
            for (int i = 0; i < count; ++i) {
                packet->payload.read_u32();
                packet->payload.read_string();
                out.killed.push_back(packet->payload.read_u8().value_or(0) != 0);
            }
            TF_CHECK_EQ(packet->payload.remaining(), 0u);
            last = out;
        }
        return last;
    }

    std::uint32_t map_of(const Hero& hero) { return player(hero).position.map_id; }
    void put(const Hero& hero, float x, float y) {
        Position to = player(hero).position;
        to.x = x;
        to.y = y;
        service<IVisibility>().relocate(player(hero), to);
    }
    Creature* creature(std::uint32_t entry, std::uint32_t map_id) {
        Creature* found = nullptr;
        world().for_each_creature([&](Creature& c) {
            if (c.entry == entry && c.position.map_id == map_id && service<IUnitStats>().is_alive(c)) found = &c;
        });
        return found;
    }
    std::size_t creatures_on(std::uint32_t map_id) {
        std::size_t count = 0;
        world().for_each_creature([&](Creature& c) { count += c.position.map_id == map_id ? 1 : 0; });
        return count;
    }
    void kill(const Hero& hero, std::uint32_t entry) {
        Creature* target = creature(entry, map_of(hero));
        TF_CHECK(target != nullptr);
        if (target) {
            service<ICombat>().deal_damage(player(hero), *target, 1'000'000, DamageSchool::holy, 0, false, true);
        }
        tw.tick();
    }
    // Gone from the game and back with CMSG_PLAYER_LOGIN, as the real client does.
    void disconnect(Hero& hero) {
        world().remove_session(hero.client.session().id());
        tw.tick();
    }
    bool reconnect(Hero& hero, std::uint32_t account) {
        hero.client = tw.connect();
        hero.client.session().set_account_id(account);
        hero.client.session().set_state(SessionState::authenticated);
        hero.client.send(Opcode::CMSG_PLAYER_LOGIN, [&](ByteBuffer& b) { b.write_u64(hero.guid.raw); });
        tw.tick();
        tw.tick();
        return world().find_player(hero.guid) != nullptr;
    }
};

}  // namespace tf::s25::test
