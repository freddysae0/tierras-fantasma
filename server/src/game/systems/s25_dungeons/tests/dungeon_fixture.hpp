// The whole server with the test dungeon (server/data/s25_dungeons/test), at the
// real entrance of dungeon 1.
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
    int heroes = 0;

    explicit DungeonWorld(const std::string& config = "")
        : tw({"*"}, "Dungeons.Folder = s25_dungeons/test\nCharacters.EnumIntervalMs = 0\n" + config) {
        TF_CHECK(tw.installed_ok());
        tw.tick();
    }

    World& world() { return tw.world(); }
    template <class T>
    T& service() { return *world().services().get<T>(); }

    Position entrance(Faction faction = Faction::seal) {
        const auto place = service<ITerrain>().place(faction == Faction::seal ? "dungeon_1_seal" : "dungeon_1_veil");
        TF_CHECK(place.has_value());
        return place ? Position{place->map_id, place->x, place->y, Facing::south} : Position{};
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
    // What the server has written in the chat of the player, since the last time.
    std::vector<std::string> notices(Hero& hero) {
        std::vector<std::string> out;
        while (auto packet = hero.client.expect(Opcode::SMSG_SERVER_MESSAGE)) {
            packet->payload.read_u8();
            out.push_back(packet->payload.read_string().value_or(""));
        }
        return out;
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
