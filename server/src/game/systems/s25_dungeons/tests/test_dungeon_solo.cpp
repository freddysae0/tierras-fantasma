// The numbers of group_size.json, played: how a fight goes for one person with
// the gear of their level and only their automatic attack.
#include "game/core/contracts/s09_items.hpp"
#include "game/core/contracts/s10_inventory.hpp"
#include "game/systems/s25_dungeons/tests/dungeon_fixture.hpp"
#include "tests/support/temp_dir.hpp"

#include <nlohmann/json.hpp>

#include <filesystem>
#include <fstream>
#include <iostream>

using namespace tf;
using namespace tf::s25::test;
using std::chrono::milliseconds;

namespace {

void wear(DungeonWorld& w, Hero& hero, std::uint32_t item) {
    constexpr std::uint8_t kFirstBagSlot = 21;
    TF_CHECK(w.service<IInventory>().add_item(w.player(hero), item, 1).ok);
    std::uint64_t guid = 0;
    for (const auto* instance : w.service<IItems>().instances(w.player(hero))) {
        if (instance->entry == item) guid = instance->guid;
    }
    hero.client.send(Opcode::CMSG_EQUIP_ITEM, [&](ByteBuffer& b) {
        b.write_u32(1);
        b.write_u8(0);
        b.write_u8(kFirstBagSlot);
        b.write_u64(guid);
    });
    w.tw.advance(milliseconds(1000));
}

struct Fight {
    bool won = false;
    int seconds = 0;
    double damage_taken = 0;  // in parts of the health of the player
};

// The health of the player is refilled on every step, to measure the whole fight.
Fight fight(DungeonWorld& w, Hero& hero, std::uint32_t entry) {
    auto& stats = w.service<IUnitStats>();
    Creature* enemy = w.creature(entry, w.map_of(hero));
    const auto guid = enemy->guid();
    w.put(hero, enemy->position.x - 1.2f, enemy->position.y);
    Fight out;
    for (int step = 0; step < 6000; ++step) {
        enemy = w.world().find_creature(guid);
        if (!enemy || !stats.is_alive(*enemy)) {
            out.won = true;
            break;
        }
        Player& player = w.player(hero);
        if (!w.service<ICombat>().victim_of(player).empty() || w.service<ICombat>().start_attack(player, *enemy)) w.tw.tick();
        const auto max = stats.max_health(player);
        out.damage_taken += 1.0 - static_cast<double>(stats.health(player)) / max;
        stats.set_health(player, max);
        out.seconds = (step + 1) / 20;
    }
    return out;
}

}  // namespace

TF_TEST(dungeon_alone_with_the_gear_of_the_level) {
    DungeonWorld w;
    auto hero = w.hero();
    for (const std::uint32_t item : {141u, 252u, 255u, 240u, 241u}) wear(w, hero, item);
    TF_CHECK(w.enter(hero) == DungeonResult::DUNGEON_OK);
    w.tw.advance(milliseconds(2000));
    for (const std::uint32_t entry : {4u, 4u, 10u, 12u}) {
        const auto result = fight(w, hero, entry);
        std::cout << "\n    entry " << entry << ": " << result.seconds << " s, " << result.damage_taken << " times their health";
        TF_CHECK(result.won);
        TF_CHECK(result.damage_taken < 1.0);  // alive at the end, and without using any skill
    }
}

// The last boss, now with an area of 35 % of the health under its victim every
// 8 s: one person who leaves it wins with what they have; one who does not, dies.
TF_TEST(dungeon_alone_wins_by_leaving_the_areas_and_dies_standing_in_them) {
    namespace fs = std::filesystem;
    const auto dir = tf::test::temp_dir("dungeon_solo_areas");
    fs::copy(TF_DATA_DIR, dir, fs::copy_options::recursive | fs::copy_options::overwrite_existing);
    const auto path = dir / "s08_creatures/creature_templates.json";
    nlohmann::json templates;
    std::ifstream(path) >> templates;
    for (auto& row : templates.at("templates")) {
        if (row.at("entry") == 12) row["script"] = "prueba";
    }
    std::ofstream(path) << templates.dump();
    std::ofstream(dir / "s08_creatures/scripts/prueba.json") << R"({
        "arena_radius": 20,
        "timers": [{"at_ms": 4000, "every_ms": 8000, "actions": [
            {"action": "zone", "shape": "circle", "radius": 1.2, "at": "victim", "warn_ms": 1500, "damage_pct": 35, "school": "FROST"}]}],
        "phases": [{"id": "unica"}]
    })";
    for (const bool dodges : {true, false}) {
        DungeonWorld w("World.DataDir = " + dir.generic_string() + "\nCombat.RandomSeed = 7\n");
        auto hero = w.hero();
        for (const std::uint32_t item : {141u, 252u, 255u, 240u, 241u}) wear(w, hero, item);
        TF_CHECK(w.enter(hero) == DungeonResult::DUNGEON_OK);
        w.tw.advance(milliseconds(2000));
        auto& stats = w.service<IUnitStats>();
        auto& combat = w.service<ICombat>();
        const auto boss = w.creature(12, w.map_of(hero))->guid();
        const auto at = w.creature(12, w.map_of(hero))->position;
        w.put(hero, at.x - 1.2f, at.y);
        stats.set_health(w.player(hero), stats.max_health(w.player(hero)));
        hero.client.take_received();
        std::size_t areas = 0;
        bool won = false;
        for (int step = 0; step < 6000 && stats.is_alive(w.player(hero)); ++step) {
            Creature* enemy = w.world().find_creature(boss);
            won = !enemy || !stats.is_alive(*enemy);
            if (won) break;
            if (combat.victim_of(w.player(hero)).empty()) combat.start_attack(w.player(hero), *enemy);
            w.tw.tick();
            const auto warned = hero.client.count(Opcode::SMSG_GROUND_ZONE);
            if (warned == 0) continue;
            areas += warned;
            hero.client.take_received();
            // To the other side of the boss, still at the reach of the sword.
            const auto& me = w.player(hero).position;
            if (dodges) w.put(hero, 2 * enemy->position.x - me.x, 2 * enemy->position.y - me.y);
        }
        std::cout << "\n    " << (dodges ? "leaving" : "standing in") << " the areas: " << areas << " areas, "
                  << (won ? "won" : "died") << " with " << stats.health(w.player(hero)) << " of " << stats.max_health(w.player(hero));
        TF_CHECK_EQ(won, dodges);
        TF_CHECK(areas > 2);
    }
}
