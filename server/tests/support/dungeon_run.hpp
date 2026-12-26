// Plays a dungeon on the real server, with the data of the game: 1 to 5 players
// of its level, with the gear of their level, go from `start` to the last boss
// and fight. For tools/dungeon_run (balance) and for the tests of the bosses.
//
// The players know what a client knows: the areas the server warns about, which
// they notice late, their own position and the units around them. They walk at
// the speed of the server, with the same inputs as a client, and use their
// automatic attack and the skills of their class, without talents nor potions.
#pragma once

#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace tf::test {

struct DungeonRunSetup {
    std::string dungeon;                 // key: "nao_sin_tripulacion"
    std::vector<std::uint8_t> classes;   // one per player; the first one leads
    std::uint64_t seed = 1;
    bool dodges = true;                  // false: attacks, but never leaves an area
    float reaction_s = 0.5f;             // average time to notice an area
    std::uint8_t level = 0;              // 0 = the middle of the dungeon's range
    int only_boss = 0;                   // 1-3: straight to that one; 0 = the whole dungeon
    int max_attempts = 3;                // per boss
    std::string data_dir;                // empty = server/data
    bool verbose = false;                // every blow of the bosses, to std::cout
};

struct MechanicDamage {
    int hits = 0;
    double health = 0.0;  // in parts of the health of a player
};

struct BossRun {
    std::uint32_t entry = 0;
    std::string name;
    bool won = false;
    int attempts = 0;                    // the last one is the one it was won in
    int deaths = 0;                      // in every attempt
    int deaths_last = 0;                 // in the last one
    double seconds = 0.0;                // of the last attempt
    double health_left = 0.0;            // of the boss at the end of the last attempt
    int areas = 0;                       // warned in the last attempt
    int areas_eaten = 0;                 // blows of an area in the last attempt
    double lowest_health = 1.0;          // the closest anybody was to dying in it
    std::map<std::string, MechanicDamage> damage;  // last attempt, by what did it
    std::map<std::uint32_t, MechanicDamage> dealt;  // last attempt, by spell (0 = weapon); in health of the boss
};

struct DungeonRunResult {
    bool entered = false;
    bool finished = false;               // every boss asked for is dead
    std::vector<BossRun> bosses;
    int packs = 0;                       // fights with normal groups
    int pack_deaths = 0;
    std::map<std::string, int> killed_by;  // entries of the packs, by deaths
    double pack_lowest_health = 1.0;
    double seconds = 0.0;                // of the game, from start to end
};

DungeonRunResult run_dungeon(const DungeonRunSetup& setup);

}  // namespace tf::test
