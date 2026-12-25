// A copy with what the other systems bring to it: a boss with a script (08) and
// the quests (16) and the experience (04) of a group.
#include "game/core/contracts/s04_experience.hpp"
#include "game/core/contracts/s12_loot.hpp"
#include "game/core/contracts/s16_quests.hpp"
#include "game/core/game_events.hpp"
#include "game/systems/s16_quests/quests.hpp"
#include "game/systems/s25_dungeons/dungeon_data.hpp"
#include "game/systems/s25_dungeons/tests/dungeon_fixture.hpp"
#include "tests/support/temp_dir.hpp"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <map>

using namespace tf;
using namespace tf::s25;
using namespace tf::s25::test;
using nlohmann::json;
using std::chrono::milliseconds;
using std::chrono::seconds;

namespace {

constexpr std::uint32_t kBoss = 9000, kSummoned = 1, kBandit = 4, kSerpent = 12;
constexpr std::uint32_t kQuestGiver = 103, kQuest = 9901;

json read(const std::filesystem::path& path) {
    std::ifstream in(path);
    return json::parse(in);
}

void write(const std::filesystem::path& path, const json& data) {
    std::filesystem::create_directories(path.parent_path());
    std::ofstream(path) << data.dump();
}

// Marks of the dungeon, without "place": the script does not know in which copy it runs.
constexpr const char* kScript = R"({
    "arena_radius": 20,
    "timers": [
        {"at_ms": 500, "actions": [
            {"action": "summon", "entry": 1, "level": 10, "group": "remeros", "at": {"mark": "after_giant"}},
            {"action": "shield_until_dead", "group": "remeros", "damage_taken_pct": 0, "delay_ms": 100}]},
        {"at_ms": 1500, "every_ms": 3000, "actions": [
            {"action": "zone", "shape": "circle", "radius": 6, "at": {"mark": "giant"}, "warn_ms": 500, "damage": 10}]},
        {"at_ms": 4000, "actions": [
            {"action": "push", "direction": 0, "speed": 3, "warn_ms": 500, "duration_ms": 5000}]}
    ],
    "phases": [{"id": "unica"}]
})";

// The data of the game, with the giant of the test dungeon changed for a boss
// with a script and a quest that asks for the last boss and its loot.
std::string own_data(const std::string& name, const char* script = kScript) {
    namespace fs = std::filesystem;
    const auto dir = tf::test::temp_dir(name);
    fs::copy(TF_DATA_DIR, dir, fs::copy_options::recursive | fs::copy_options::overwrite_existing);

    auto templates = read(dir / "s08_creatures/creature_templates.json");
    templates["templates"].push_back(json::parse(R"({
        "entry": 9000, "name": "Capitán de prueba", "level_min": 12, "level_max": 12, "rank": 3, "faction": "HOSTILE",
        "type": "UNDEAD", "combat_radius": 0.5, "leash_radius": 25, "sprite_key": "mob.wolf", "script": "prueba"})"));
    write(dir / "s08_creatures/creature_templates.json", templates);
    write(dir / "s08_creatures/scripts/prueba.json", json::parse(script));

    auto dungeon = read(dir / "s25_dungeons/test/prueba.json");
    dungeon["bosses"][0]["entry"] = kBoss;
    write(dir / "s25_dungeons/test/prueba.json", dungeon);

    write(dir / "s16_quests/mazmorra.json", json::parse(R"({"quests": [{
        "id": 9901, "quest_level": 12, "min_level": 1, "starter_npc": 103, "ender_npc": 103, "reward_xp": 100,
        "objectives": [{"type": "kill", "target": 12, "count": 1}, {"type": "collect", "target": 411, "count": 1}]
    }]})"));
    write(dir / "s16_quests/mazmorra_textos.json", json::parse(R"({"locale": "es-ES", "greetings": {}, "quests": {"9901": {
        "title": "El Cuélebre", "details": "Baja.", "objectives": "Mata al Cuélebre.", "completion": "Bien.",
        "objective_texts": ["Cuélebre", "Ámbar"]
    }}})"));
    return "World.DataDir = " + dir.generic_string() +
           "\nQuests.TemplatesFile = s16_quests/mazmorra.json\nQuests.TextsFile = s16_quests/mazmorra_textos.json\n";
}

void refill(DungeonWorld& w, const Hero& hero) {
    auto& stats = w.service<IUnitStats>();
    if (stats.is_alive(w.player(hero))) stats.set_health(w.player(hero), stats.max_health(w.player(hero)));
}

void hit_boss(DungeonWorld& w, const Hero& hero, std::uint32_t amount) {
    w.service<ICombat>().deal_damage(w.player(hero), *w.creature(kBoss, w.map_of(hero)), amount, DamageSchool::holy, 0, false, true);
}

std::size_t count_of(DungeonWorld& w, std::uint32_t entry, std::uint32_t map_id) {
    std::size_t count = 0;
    w.world().for_each_creature([&](Creature& c) { count += c.entry == entry && c.position.map_id == map_id ? 1 : 0; });
    return count;
}

GroupSizeRules rules() {
    std::string error;
    return *parse_group_size(read(std::filesystem::path(TF_DATA_DIR) / "s25_dungeons/rules/group_size.json"), error);
}

void accept_quest(DungeonWorld& w, const Hero& hero) {
    Creature* giver = w.service<ICreatures>().spawn(kQuestGiver, w.player(hero).position);
    TF_CHECK(giver != nullptr);
    auto& quests = dynamic_cast<s16::QuestService&>(w.service<IQuests>());
    if (giver) TF_CHECK(quests.accept(w.player(hero), *giver, kQuest) == QuestResult::QUEST_RESULT_ACCEPTED);
}

const s16::QuestLogEntry& quest_of(DungeonWorld& w, const Hero& hero) {
    auto& quests = dynamic_cast<s16::QuestService&>(w.service<IQuests>());
    return *quests.progress(w.player(hero)).find(kQuest);
}

}  // namespace

TF_TEST(dungeon_scripted_boss_fights_only_in_its_copy) {
    DungeonWorld w(own_data("dungeon_script_copy"));
    auto hero = w.hero();
    auto mate = w.hero();
    auto stranger = w.hero();
    w.group(hero, mate);
    for (auto* who : {&hero, &mate, &stranger}) TF_CHECK(w.enter(*who) == DungeonResult::DUNGEON_OK);
    const auto here = w.map_of(hero), there = w.map_of(stranger);
    TF_CHECK(here != there);
    // In the other copy, as close to the fight as one can be without starting theirs.
    w.kill(stranger, kBandit);
    w.kill(stranger, kBandit);
    w.put(stranger, 17.5f, 6.5f);
    w.put(hero, 27.5f, 7.5f);
    w.put(mate, 34.5f, 7.5f);
    w.tw.advance(seconds(1));
    refill(w, stranger);
    const auto stranger_health = w.service<IUnitStats>().health(w.player(stranger));
    for (auto* who : {&hero, &mate, &stranger}) who->client.take_received();

    hit_boss(w, hero, 1);
    w.tw.advance(milliseconds(900));

    // The summoned one: in this copy, and set to the two of them.
    TF_CHECK_EQ(count_of(w, kSummoned, here), std::size_t(1));
    TF_CHECK_EQ(count_of(w, kSummoned, there), std::size_t(0));
    if (Creature* summoned = w.creature(kSummoned, here)) {
        SpawnRequest outside;
        outside.entry = kSummoned;
        outside.level = 10;
        outside.position = w.entrance();
        const auto& stats = w.service<IUnitStats>();
        const double normal = stats.max_health(*w.service<ICreatures>().spawn_at(outside));
        const auto sizes = rules();
        TF_CHECK(std::abs(stats.max_health(*summoned) / normal - sizes.normal.health[1]) < 0.02);
        TF_CHECK_EQ(w.service<IDungeons>().damage_multiplier(*summoned), sizes.normal.damage[1]);
    }
    const auto shielded = w.service<IUnitStats>().health(*w.creature(kBoss, here));
    hit_boss(w, hero, 100);
    TF_CHECK_EQ(w.service<IUnitStats>().health(*w.creature(kBoss, here)), shielded);

    // Areas and pushes: for these two, and the walls stop them.
    const float from_x = w.player(mate).position.x;
    float furthest = from_x;
    for (int i = 0; i < 40; ++i) {
        refill(w, hero);
        refill(w, mate);
        w.tw.advance(milliseconds(250));
        const auto& at = w.player(mate).position;
        furthest = std::max(furthest, at.x);
        TF_CHECK_EQ(at.map_id, here);
        TF_CHECK(w.service<ITerrain>().is_walkable(at.map_id, at.x, at.y));
    }
    TF_CHECK(furthest > from_x + 1.0f);  // it did push
    TF_CHECK(furthest < 39.0f);          // up to the wall of the room
    TF_CHECK(mate.client.count(Opcode::SMSG_GROUND_ZONE) > 0);
    TF_CHECK_EQ(stranger.client.count(Opcode::SMSG_GROUND_ZONE), std::size_t(0));
    TF_CHECK_EQ(stranger.client.count(Opcode::SMSG_ENCOUNTER), std::size_t(0));
    TF_CHECK_EQ(w.service<IUnitStats>().health(w.player(stranger)), stranger_health);
    TF_CHECK_EQ(w.player(stranger).position.x, 17.5f);
    TF_CHECK(w.service<ITerrain>().is_walkable(there, 20.5f, 6.5f));  // their door never closed
}

TF_TEST(dungeon_scripted_boss_starts_again_from_nothing_after_the_group_dies) {
    DungeonWorld w(own_data("dungeon_script_wipe"));
    auto hero = w.hero();
    auto mate = w.hero();
    w.group(hero, mate);
    w.enter(hero);
    w.enter(mate);
    const auto map = w.map_of(hero);
    const auto door = [&] { return w.service<ITerrain>().is_walkable(map, 20.5f, 6.5f); };
    const auto home = w.creature(kBoss, map)->position;
    auto& stats = w.service<IUnitStats>();

    for (int attempt = 0; attempt < 2; ++attempt) {
        w.put(hero, 27.5f, 7.5f);
        w.put(mate, 34.5f, 7.5f);
        hit_boss(w, hero, 50);
        for (int i = 0; i < 18; ++i) {
            refill(w, hero);
            refill(w, mate);
            w.tw.advance(milliseconds(250));
        }
        TF_CHECK_EQ(count_of(w, kSummoned, map), std::size_t(1));  // the second time too: not two
        TF_CHECK(!door());
        for (auto* who : {&hero, &mate}) {
            w.service<ICombat>().deal_damage(*w.creature(kBoss, map), w.player(*who), 1'000'000, DamageSchool::holy, 0, false, true);
            w.tw.tick();
            TF_CHECK(w.service<IDeath>().is_dead(w.player(*who)));
        }
        w.tw.advance(seconds(10));
        Creature* boss = w.creature(kBoss, map);
        TF_CHECK(boss != nullptr);
        if (!boss) return;
        TF_CHECK(!w.service<ICreatures>().in_combat(*boss));
        TF_CHECK_EQ(stats.health(*boss), stats.max_health(*boss));
        TF_CHECK(std::hypot(boss->position.x - home.x, boss->position.y - home.y) < 0.5f);
        TF_CHECK_EQ(count_of(w, kSummoned, map), std::size_t(0));
        TF_CHECK(door());
        for (auto* who : {&hero, &mate}) {
            who->client.send(Opcode::CMSG_REPOP_REQUEST);
            w.tw.tick();
            TF_CHECK(!w.service<IDeath>().is_dead(w.player(*who)));
            who->client.take_received();
        }
        w.tw.advance(seconds(4));
        for (auto* who : {&hero, &mate}) TF_CHECK_EQ(who->client.count(Opcode::SMSG_GROUND_ZONE), std::size_t(0));
    }
}

TF_TEST(dungeon_quest_counts_the_boss_and_its_loot) {
    DungeonWorld w(own_data("dungeon_quest"));
    auto hero = w.hero();
    accept_quest(w, hero);
    w.enter(hero);
    Creature* serpent = w.creature(kSerpent, w.map_of(hero));
    const auto corpse = serpent->guid();
    w.put(hero, serpent->position.x - 1.0f, serpent->position.y);
    w.kill(hero, kSerpent);
    TF_CHECK_EQ(static_cast<int>(quest_of(w, hero).progress[0]), 1);
    TF_CHECK_EQ(static_cast<int>(quest_of(w, hero).progress[1]), 0);

    hero.client.take_received();
    hero.client.send(Opcode::CMSG_LOOT, [&](ByteBuffer& b) { b.write_u64(corpse.raw); });
    w.tw.tick();
    auto loot = hero.client.expect(Opcode::SMSG_LOOT_RESPONSE);
    TF_CHECK(loot.has_value());
    if (!loot) return;
    loot->payload.read_u64();
    const auto loot_id = loot->payload.read_u32().value_or(0);
    hero.client.send(Opcode::CMSG_AUTOLOOT_ALL, [&](ByteBuffer& b) { b.write_u32(loot_id); });
    w.tw.advance(milliseconds(200));
    TF_CHECK_EQ(static_cast<int>(quest_of(w, hero).progress[1]), 1);
    TF_CHECK(quest_of(w, hero).status == QuestState::QUEST_COMPLETE);
}

TF_TEST(dungeon_kill_counts_for_the_living_of_the_group_in_the_copy) {
    DungeonWorld w(own_data("dungeon_group_kill"));
    auto hero = w.hero();
    auto mate = w.hero();
    auto fallen = w.hero();
    auto outside = w.hero();
    for (auto* other : {&mate, &fallen, &outside}) w.group(hero, *other);
    for (auto* who : {&hero, &mate, &fallen, &outside}) accept_quest(w, *who);
    for (auto* who : {&hero, &mate, &fallen}) TF_CHECK(w.enter(*who) == DungeonResult::DUNGEON_OK);
    for (auto* who : {&hero, &mate, &fallen}) w.put(*who, 45.5f, 7.5f);
    w.service<ICombat>().deal_damage(*w.creature(kSerpent, w.map_of(hero)), w.player(fallen), 1'000'000, DamageSchool::holy, 0, false, true);
    w.tw.tick();
    TF_CHECK(w.service<IDeath>().is_dead(w.player(fallen)));

    const auto& xp = w.service<IExperience>();
    // They already have some: finding the place of the entrance gives it.
    std::map<const Hero*, std::uint32_t> before;
    for (auto* who : {&hero, &mate, &fallen, &outside}) before[who] = xp.xp(w.player(*who));
    w.kill(hero, kSerpent);
    for (auto* who : {&hero, &mate}) {
        TF_CHECK(xp.xp(w.player(*who)) > before[who]);
        TF_CHECK_EQ(static_cast<int>(quest_of(w, *who).progress[0]), 1);
    }
    TF_CHECK_EQ(xp.xp(w.player(hero)) - before[&hero], xp.xp(w.player(mate)) - before[&mate]);  // the same level: the same share
    for (auto* who : {&fallen, &outside}) {
        TF_CHECK_EQ(xp.xp(w.player(*who)), before[who]);
        TF_CHECK_EQ(static_cast<int>(quest_of(w, *who).progress[0]), 0);
    }
}

// A warned area that takes a part of the health must matter to one person too:
// its percentage has its own list, and its fixed damage goes on as any other.
TF_TEST(dungeon_percentages_of_the_mechanics_have_their_own_group_scale) {
    const auto config = own_data("dungeon_percentages", R"({
        "arena_radius": 20,
        "timers": [
            {"at_ms": 500, "actions": [{"action": "zone", "shape": "circle", "radius": 12, "at": {"mark": "giant"}, "warn_ms": 500, "damage_pct": 35, "school": "FROST"}]},
            {"at_ms": 1500, "actions": [{"action": "zone", "shape": "circle", "radius": 12, "at": {"mark": "giant"}, "warn_ms": 500, "damage": 100, "school": "SHADOW"}]}
        ],
        "phases": [{"id": "unica"}]
    })");
    const auto sizes = read(std::filesystem::path(TF_DATA_DIR) / "s25_dungeons/rules/group_size.json");
    for (const std::size_t players : {std::size_t(1), std::size_t(2)}) {
        DungeonWorld w(config);
        std::vector<Hero> heroes;
        for (std::size_t i = 0; i < players; ++i) heroes.push_back(w.hero());
        if (players == 2) w.group(heroes[0], heroes[1]);
        for (auto& who : heroes) {
            w.enter(who);
            w.put(who, 27.5f, 7.5f);
        }
        const auto victim = w.player(heroes[0]).guid();
        std::uint32_t part = 0, fixed = 0;
        w.world().events().subscribe<DamageDealt>([&](const DamageDealt& e) {
            if (e.victim != victim) return;
            if (e.school == DamageSchool::frost) part = e.amount;
            if (e.school == DamageSchool::shadow) fixed = e.amount;
        });
        const double max = w.service<IUnitStats>().max_health(w.player(heroes[0]));
        hit_boss(w, heroes[0], 1);
        for (int i = 0; i < 14; ++i) {
            for (auto& who : heroes) refill(w, who);
            w.tw.advance(milliseconds(200));
        }
        TF_CHECK(std::abs(part - max * 0.35 * sizes.at("mechanics").at(players - 1).get<double>()) <= 1.0);
        TF_CHECK(std::abs(fixed - 100.0 * sizes.at("boss").at("damage").at(players - 1).get<double>()) <= 1.0);
    }
}

// The kill belongs to the group that claimed the creature, whatever happens to
// the one who gave the first blow.
TF_TEST(dungeon_kill_stays_with_the_group_if_the_first_to_hit_goes_away) {
    enum class Goes { leaves_group, breaks_group, disconnects };
    const auto config = own_data("dungeon_claim");
    for (const auto how : {Goes::leaves_group, Goes::breaks_group, Goes::disconnects}) {
        DungeonWorld w(config);
        auto hero = w.hero();
        auto mate = w.hero();
        auto third = w.hero();
        w.group(hero, mate);
        std::vector<Hero*> stay{&mate};
        if (how != Goes::breaks_group) {
            w.group(hero, third);
            stay.push_back(&third);
        }
        accept_quest(w, hero);
        w.enter(hero);
        for (auto* who : stay) {
            accept_quest(w, *who);
            w.enter(*who);
            w.put(*who, 45.5f, 7.5f);
        }
        const auto map = w.map_of(mate);
        const auto serpent = w.creature(kSerpent, map)->guid();
        w.put(hero, 45.5f, 7.5f);
        w.service<ICombat>().deal_damage(w.player(hero), *w.creature(kSerpent, map), 1, DamageSchool::holy, 0, false, true);
        if (how == Goes::disconnects) {
            w.disconnect(hero);
            for (int i = 0; i < 90; ++i) {
                if (w.service<IUnitStats>().is_alive(w.player(mate))) refill(w, mate);
                refill(w, third);
                w.service<ICombat>().deal_damage(w.player(mate), *w.creature(kSerpent, map), 1, DamageSchool::holy, 0, false, true);
                w.tw.advance(milliseconds(250));
            }
            TF_CHECK(w.world().find_player(hero.guid) == nullptr);
        } else {
            hero.client.send(Opcode::CMSG_GROUP_LEAVE);
            w.tw.tick();
            w.put(hero, 3.5f, 7.5f);  // and far from the corpse
        }

        const auto& xp = w.service<IExperience>();
        const auto xp_of = [&](const Hero* who) { return xp.xp(w.player(*who)); };
        const auto mate_before = xp_of(stay.front()), last_before = xp_of(stay.back());
        const auto hero_before = how == Goes::disconnects ? 0u : xp_of(&hero);
        w.kill(mate, kSerpent);
        TF_CHECK(xp_of(stay.front()) > mate_before && xp_of(stay.back()) > last_before);
        for (const auto* who : stay) {
            TF_CHECK_EQ(static_cast<int>(quest_of(w, *who).progress[0]), 1);
            TF_CHECK(w.service<ILoot>().is_lootable_by(serpent, w.player(*who)));
        }
        if (how == Goes::disconnects) continue;
        TF_CHECK_EQ(xp_of(&hero), hero_before);
        TF_CHECK_EQ(static_cast<int>(quest_of(w, hero).progress[0]), 0);
        if (how == Goes::leaves_group) TF_CHECK(!w.service<ILoot>().is_lootable_by(serpent, w.player(hero)));
    }
}
