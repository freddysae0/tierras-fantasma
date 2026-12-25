// What happens inside a copy: bosses, their doors, death, loot and group size.
#include "game/core/contracts/s10_inventory.hpp"
#include "game/core/contracts/s12_loot.hpp"
#include "game/systems/s12_loot/loot_service.hpp"
#include "game/systems/s25_dungeons/dungeon_data.hpp"
#include "game/systems/s25_dungeons/tests/dungeon_fixture.hpp"
#include "game/systems/s21_movement/tests/movement_test_helpers.hpp"

#include <cmath>
#include <filesystem>
#include <fstream>

using namespace tf;
using namespace tf::s25;
using namespace tf::s25::test;
using std::chrono::milliseconds;
using std::chrono::seconds;

namespace {

constexpr std::uint32_t kBandit = 4, kGiant = 10, kSerpent = 12;

// A blow that wakes the boss up without killing it.
void provoke(DungeonWorld& w, const Hero& hero, std::uint32_t entry) {
    w.service<ICombat>().deal_damage(w.player(hero), *w.creature(entry, w.map_of(hero)), 1, DamageSchool::holy, 0, false, true);
}

void die(DungeonWorld& w, const Hero& hero, std::uint32_t killer) {
    w.service<ICombat>().deal_damage(*w.creature(killer, w.map_of(hero)), w.player(hero), 1'000'000, DamageSchool::holy, 0, false, true);
    w.tw.tick();
    TF_CHECK(w.service<IDeath>().is_dead(w.player(hero)));
}

void release(DungeonWorld& w, Hero& hero) {
    hero.client.send(Opcode::CMSG_REPOP_REQUEST);
    w.tw.tick();
}

GroupSizeRules rules() {
    std::ifstream in(std::filesystem::path(TF_DATA_DIR) / "s25_dungeons/rules/group_size.json");
    std::string error;
    return *parse_group_size(nlohmann::json::parse(in), error);
}

}  // namespace

TF_TEST(dungeon_full_run_wins_loots_and_leaves) {
    DungeonWorld w;
    auto hero = w.hero();
    w.enter(hero);
    const auto before = w.player(hero).position;
    w.kill(hero, kBandit);
    w.kill(hero, kBandit);
    TF_CHECK(!w.service<ITerrain>().is_walkable(kFirstMap, 38.5f, 6.5f));
    hero.client.take_received();
    w.kill(hero, kGiant);
    TF_CHECK(hero.client.count(Opcode::SMSG_XP_GAINED) > 0);  // as outside
    TF_CHECK(w.service<ITerrain>().is_walkable(kFirstMap, 38.5f, 6.5f));

    // The corpse of the last boss has its loot, and it can be taken.
    Creature* serpent = w.creature(kSerpent, kFirstMap);
    const auto corpse = serpent->guid();
    w.put(hero, serpent->position.x - 1.0f, serpent->position.y);
    w.kill(hero, kSerpent);
    w.tw.tick();
    const auto state = w.state(hero);
    TF_CHECK(state && state->killed.at(0) && state->killed.at(1));
    hero.client.take_received();
    hero.client.send(Opcode::CMSG_LOOT, [&](ByteBuffer& b) { b.write_u64(corpse.raw); });
    w.tw.tick();
    auto loot = hero.client.expect(Opcode::SMSG_LOOT_RESPONSE);
    TF_CHECK(loot.has_value());
    if (loot) {
        TF_CHECK_EQ(loot->payload.read_u64().value_or(0), corpse.raw);
        loot->payload.read_u32();
        TF_CHECK_EQ(static_cast<int>(loot->payload.read_u8().value_or(9)), static_cast<int>(LootResult::LOOT_OK));
    }

    w.tw.advance(seconds(10));  // out of combat
    TF_CHECK(w.leave(hero) == DungeonResult::DUNGEON_OK);
    TF_CHECK(w.player(hero).position.map_id != before.map_id);
}

TF_TEST(dungeon_boss_room_closes_during_the_fight_and_opens_when_it_ends) {
    DungeonWorld w;
    auto hero = w.hero();
    w.enter(hero);
    w.put(hero, 24.5f, 6.5f);
    const auto door = [&] { return w.service<ITerrain>().is_walkable(kFirstMap, 20.5f, 6.5f); };
    TF_CHECK(door());
    provoke(w, hero, kGiant);
    w.tw.advance(seconds(1));
    TF_CHECK(door());  // the group has a moment to come in
    for (int i = 0; i < 12; ++i) {  // it keeps fighting
        w.service<IUnitStats>().set_health(w.player(hero), w.service<IUnitStats>().max_health(w.player(hero)));
        provoke(w, hero, kGiant);
        w.tw.advance(milliseconds(250));
    }
    TF_CHECK(!door());
    w.kill(hero, kGiant);
    w.tw.advance(milliseconds(500));
    TF_CHECK(door());
}

TF_TEST(dungeon_door_that_closes_does_not_trap_anybody) {
    DungeonWorld w;
    auto hero = w.hero();
    auto other = w.hero();
    w.group(hero, other);
    w.enter(hero);
    w.enter(other);
    w.put(hero, 24.5f, 6.5f);
    w.put(other, 20.9f, 6.5f);  // in the doorway
    for (int i = 0; i < 16; ++i) {
        w.service<IUnitStats>().set_health(w.player(hero), w.service<IUnitStats>().max_health(w.player(hero)));
        provoke(w, hero, kGiant);
        w.tw.advance(milliseconds(250));
    }
    const auto& at = w.player(other).position;
    TF_CHECK(w.service<ITerrain>().is_walkable(at.map_id, at.x, at.y));
    TF_CHECK(at.x > 22.0f);  // with the rest, not out
}

TF_TEST(dungeon_death_comes_back_at_the_start_and_later_at_the_last_boss) {
    DungeonWorld w;
    auto hero = w.hero();
    w.enter(hero);
    w.put(hero, 15.5f, 6.5f);
    die(w, hero, kBandit);
    release(w, hero);
    TF_CHECK(!w.service<IDeath>().is_dead(w.player(hero)));  // alive, not a ghost looking for its body
    TF_CHECK_EQ(w.map_of(hero), kFirstMap);
    TF_CHECK_EQ(w.player(hero).position.x, 3.5f);

    w.kill(hero, kGiant);
    w.put(hero, 30.5f, 6.5f);
    die(w, hero, kSerpent);
    release(w, hero);
    TF_CHECK_EQ(w.map_of(hero), kFirstMap);
    TF_CHECK_EQ(w.player(hero).position.x, 23.5f);
}

TF_TEST(dungeon_dead_cannot_come_back_into_the_fight) {
    DungeonWorld w;
    auto hero = w.hero();
    auto other = w.hero();
    w.group(hero, other);
    w.enter(hero);
    w.enter(other);
    w.put(hero, 24.5f, 6.5f);
    w.put(other, 26.5f, 6.5f);
    const auto keep_fighting = [&](int quarters) {
        for (int i = 0; i < quarters; ++i) {
            w.service<IUnitStats>().set_health(w.player(hero), w.service<IUnitStats>().max_health(w.player(hero)));
            provoke(w, hero, kGiant);
            w.tw.advance(milliseconds(250));
        }
    };
    keep_fighting(16);
    die(w, other, kGiant);
    release(w, other);
    TF_CHECK_EQ(w.player(other).position.x, 3.5f);
    keep_fighting(2);
    const Reach reach(w.service<ITerrain>(), kFirstMap, w.player(other).position);
    const auto giant = w.creature(kGiant, kFirstMap)->position;
    TF_CHECK(!reach.contains(giant.x, giant.y));
}

TF_TEST(dungeon_disconnected_dead_inside_does_not_stay_dead_on_another_map) {
    DungeonWorld w("Dungeons.EmptyMinutes = 1\n");
    auto hero = w.hero();
    const auto account = w.player(hero).account_id;
    w.enter(hero);
    die(w, hero, kBandit);
    w.disconnect(hero);
    w.tw.advance(std::chrono::minutes(2), milliseconds(500));
    TF_CHECK(w.reconnect(hero, account));
    if (!w.world().find_player(hero.guid)) return;
    TF_CHECK_EQ(w.map_of(hero), 0u);
    TF_CHECK(!w.service<IDeath>().is_dead(w.player(hero)));
}

TF_TEST(dungeon_creatures_are_set_to_the_size_of_the_group) {
    DungeonWorld w;
    const auto sizes = rules();
    auto hero = w.hero();
    auto other = w.hero();
    w.group(hero, other);
    w.enter(hero);
    w.tw.advance(seconds(2));
    auto& stats = w.service<IUnitStats>();
    Creature& giant = *w.creature(kGiant, kFirstMap);
    const double alone = stats.max_health(giant);
    TF_CHECK_EQ(w.service<IDungeons>().damage_multiplier(giant), sizes.elite.damage[0]);

    w.enter(other);
    w.tw.advance(seconds(2));
    const double two = stats.max_health(giant);
    TF_CHECK(std::abs(two / alone - sizes.elite.health[1] / sizes.elite.health[0]) < 0.02);
    TF_CHECK_EQ(stats.health(giant), stats.max_health(giant));  // full before the fight
    TF_CHECK_EQ(w.service<IDungeons>().damage_multiplier(giant), sizes.elite.damage[1]);

    // Nothing changes once the fight is on.
    provoke(w, hero, kGiant);
    TF_CHECK(w.leave(other) == DungeonResult::DUNGEON_OK);
    provoke(w, hero, kGiant);
    w.tw.advance(seconds(1));
    TF_CHECK_EQ(static_cast<double>(stats.max_health(giant)), two);

    // Outside a dungeon there is no scale.
    Creature* bandit = w.service<ICreatures>().spawn(kBandit, w.entrance());
    TF_CHECK_EQ(w.service<IDungeons>().damage_multiplier(*bandit), 1.0f);
}

TF_TEST(dungeon_group_loot_is_for_those_in_the_copy) {
    DungeonWorld w;
    auto hero = w.hero();
    auto other = w.hero();
    auto outside = w.hero();
    w.group(hero, other);
    w.group(hero, outside);
    w.enter(hero);
    w.enter(other);
    Creature* serpent = w.creature(kSerpent, kFirstMap);
    const auto corpse = serpent->guid();
    w.put(hero, serpent->position.x - 1.0f, serpent->position.y);
    w.put(other, serpent->position.x - 1.5f, serpent->position.y);
    w.kill(hero, kSerpent);
    const auto open = [&](Hero& who) {
        who.client.take_received();
        who.client.send(Opcode::CMSG_LOOT, [&](ByteBuffer& b) { b.write_u64(corpse.raw); });
        w.tw.tick();
        auto reply = who.client.expect(Opcode::SMSG_LOOT_RESPONSE);
        if (!reply) return LootResult::LOOT_NOT_FOUND;
        reply->payload.read_u64();
        reply->payload.read_u32();
        return static_cast<LootResult>(reply->payload.read_u8().value_or(255));
    };
    TF_CHECK(open(outside) != LootResult::LOOT_OK);
    const int with_rights = (open(hero) == LootResult::LOOT_OK ? 1 : 0) + (open(other) == LootResult::LOOT_OK ? 1 : 0);
    TF_CHECK(with_rights >= 1);  // whose turn it is, as outside (12)
}

// Five against a boss with the health of one: the rest disconnect, one starts
// the fight, and they come back to where they were.
TF_TEST(dungeon_fight_grows_with_whoever_comes_back_to_it) {
    DungeonWorld w;
    const auto sizes = rules();
    auto hero = w.hero();
    auto other = w.hero();
    const auto account = w.player(other).account_id;
    w.group(hero, other);
    w.enter(hero);
    w.enter(other);
    w.disconnect(other);
    TF_CHECK(w.world().find_player(other.guid) == nullptr);
    w.tw.advance(seconds(2));
    auto& stats = w.service<IUnitStats>();
    auto& dungeons = w.service<IDungeons>();
    Creature& giant = *w.creature(kGiant, kFirstMap);
    TF_CHECK_EQ(dungeons.damage_multiplier(giant), sizes.elite.damage[0]);
    provoke(w, hero, kGiant);
    stats.set_health(giant, stats.max_health(giant) / 2);
    const double alone = stats.max_health(giant);

    TF_CHECK(w.reconnect(other, account));
    stats.set_health(w.player(hero), stats.max_health(w.player(hero)));
    w.tw.advance(milliseconds(1500));
    TF_CHECK(w.service<ICreatures>().in_combat(giant));
    TF_CHECK(std::abs(stats.max_health(giant) / alone - sizes.elite.health[1] / sizes.elite.health[0]) < 0.02);
    TF_CHECK(std::abs(static_cast<double>(stats.health(giant)) / stats.max_health(giant) - 0.5) < 0.02);
    TF_CHECK_EQ(dungeons.damage_multiplier(giant), sizes.elite.damage[1]);

    // Never down: not even if they leave again.
    const auto two = stats.max_health(giant);
    TF_CHECK(w.leave(other) == DungeonResult::DUNGEON_OK);
    provoke(w, hero, kGiant);
    stats.set_health(w.player(hero), stats.max_health(w.player(hero)));
    w.tw.advance(milliseconds(1500));
    TF_CHECK_EQ(stats.max_health(giant), two);
}

// 02, R42: cutting the connection neither saves anybody nor resets a boss.
TF_TEST(dungeon_disconnecting_in_a_fight_leaves_the_body_in_it) {
    DungeonWorld w;
    auto hero = w.hero();
    const auto account = w.player(hero).account_id;
    w.enter(hero);
    w.put(hero, 29.5f, 7.5f);
    auto& stats = w.service<IUnitStats>();
    provoke(w, hero, kGiant);
    Creature& giant = *w.creature(kGiant, kFirstMap);
    w.tw.advance(milliseconds(500));
    tf::test::s21::send_input(hero.client, 500, 7);
    w.tw.tick();
    stats.set_health(w.player(hero), stats.max_health(w.player(hero)));
    const auto health = stats.health(w.player(hero));
    const Player* body = &w.player(hero);

    w.disconnect(hero);
    w.tw.advance(seconds(6));
    TF_CHECK(w.world().find_player(hero.guid) == body);
    if (w.world().find_player(hero.guid) != body) return;
    TF_CHECK(w.service<ICreatures>().in_combat(giant));
    TF_CHECK(stats.health(w.player(hero)) < health);

    // Back in time: the same body, in the same fight, and its client knows it all.
    TF_CHECK(w.reconnect(hero, account));
    TF_CHECK(&w.player(hero) == body);
    TF_CHECK(w.service<ICreatures>().in_combat(giant));
    TF_CHECK_EQ(hero.client.count(Opcode::SMSG_LOGIN_VERIFY_WORLD), std::size_t(1));
    TF_CHECK(hero.client.count(Opcode::SMSG_OBJECT_CREATE) >= 2);  // itself and the giant
    TF_CHECK(hero.client.count(Opcode::SMSG_UNIT_STATS) >= 1);
    auto combat = hero.client.expect(Opcode::SMSG_COMBAT_STATE);
    TF_CHECK(combat && combat->payload.read_u8().value_or(9) == 1);
    const auto x = w.player(hero).position.x;
    for (std::uint32_t step = 1; step <= 5; ++step) {  // a new client counts from 1
        tf::test::s21::send_input(hero.client, step, 7);
        w.tw.tick();
    }
    TF_CHECK(w.player(hero).position.x < x - 0.5f);

    // Killed while nobody plays it: dead for whoever comes back.
    w.disconnect(hero);
    die(w, hero, kGiant);
    TF_CHECK(w.reconnect(hero, account));
    TF_CHECK(w.service<IDeath>().is_dead(w.player(hero)));
    TF_CHECK_EQ(hero.client.count(Opcode::SMSG_PLAYER_DIED), std::size_t(1));
}

// 12, R20-R25: the prize of a boss is rolled by those in the copy. One wins in
// the room and another once it is out of the dungeon: each has its own, once.
TF_TEST(dungeon_boss_prizes_are_rolled_by_those_in_the_copy) {
    constexpr std::uint32_t kPrize = 140, kOtherPrize = 141;
    DungeonWorld w;
    auto& drops = dynamic_cast<loot::LootService&>(w.service<ILoot>());
    TF_CHECK_EQ(drops.tables().add_file(nlohmann::json::parse(R"({ "additions": [ { "loot_id": 12, "entries": [
        { "item": 140, "chance": 100000 }, { "item": 141, "chance": 100000 } ] } ] })"), "test"), std::string());
    TF_CHECK_EQ(drops.tables().finish(), std::string());
    auto hero = w.hero();
    auto other = w.hero();
    auto outside = w.hero();
    w.group(hero, other);
    w.group(hero, outside);
    w.enter(hero);
    w.enter(other);
    Creature* serpent = w.creature(kSerpent, kFirstMap);
    const auto corpse = serpent->guid();
    w.put(hero, serpent->position.x - 1.0f, serpent->position.y);
    w.put(other, serpent->position.x - 1.5f, serpent->position.y);
    w.kill(hero, kSerpent);
    for (auto* who : {&hero, &other, &outside}) who->client.take_received();
    hero.client.send(Opcode::CMSG_LOOT, [&](ByteBuffer& b) { b.write_u64(corpse.raw); });
    w.tw.tick();
    TF_CHECK_EQ(outside.client.count(Opcode::SMSG_LOOT_START_ROLL), std::size_t(0));
    std::map<std::uint32_t, std::uint32_t> rolls;  // item -> roll
    while (auto packet = other.client.expect(Opcode::SMSG_LOOT_START_ROLL)) {
        const auto roll = packet->payload.read_u32().value_or(0);
        packet->payload.read_u32();
        packet->payload.read_u8();
        rolls[packet->payload.read_u32().value_or(0)] = roll;
    }
    TF_CHECK(rolls.contains(kPrize) && rolls.contains(kOtherPrize));
    const auto choose = [&](Hero& who, std::uint32_t item, LootRollChoice choice) {
        who.client.send(Opcode::CMSG_LOOT_ROLL, [&](ByteBuffer& b) {
            b.write_u32(rolls[item]);
            b.write_u8(static_cast<std::uint8_t>(choice));
        });
        w.tw.tick();
    };
    choose(hero, kPrize, LootRollChoice::LOOT_ROLL_GREED);
    choose(other, kPrize, LootRollChoice::LOOT_ROLL_PASS);
    choose(other, kOtherPrize, LootRollChoice::LOOT_ROLL_GREED);
    w.tw.advance(seconds(10));  // out of combat
    TF_CHECK(w.leave(other) == DungeonResult::DUNGEON_OK);
    w.tw.advance(seconds(55));  // hero says nothing about the second one: it passes
    const auto& bags = w.service<IInventory>();
    TF_CHECK_EQ(bags.count_item(w.player(hero), kPrize), 1u);
    TF_CHECK_EQ(bags.count_item(w.player(other), kPrize), 0u);
    TF_CHECK_EQ(bags.count_item(w.player(hero), kOtherPrize), 0u);
    TF_CHECK_EQ(bags.count_item(w.player(other), kOtherPrize), 1u);
}
