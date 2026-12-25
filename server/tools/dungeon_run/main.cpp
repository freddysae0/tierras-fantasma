// Plays the dungeons of the game on the real server with simulated players
// (tests/support/dungeon_run.hpp) and says how each boss goes.
//
//   tf_dungeon_run [--dungeon nao_sin_tripulacion|all] [--party warrior] [--boss 1]
//                  [--seeds 3] [--first-seed 1] [--still 1] [--reaction 0.5]
//                  [--attempts 3] [--level 12] [--data server/data] [--detail 1] [--verbose 1]
//
// --party: names of classes with commas; `solo` = each of the four classes alone,
// `group` = warrior, priest, rogue and two mages, `all` = both. --boss goes
// straight to that boss, without the groups on the way. --still 1: they fight but
// never leave an area. Exit code 1 if somebody could not finish.
#include "tests/support/dungeon_run.hpp"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <exception>
#include <filesystem>
#include <iostream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

#include "common/log.hpp"

namespace {

using tf::test::DungeonRunSetup;

const std::map<std::string, std::uint8_t>& classes() {
    static const std::map<std::string, std::uint8_t> table = {{"warrior", 1}, {"rogue", 4}, {"priest", 5}, {"mage", 7}};
    return table;
}

// In the order of their ids.
const std::vector<std::string> kDungeons = {"nao_sin_tripulacion",   "veta_que_respira", "scriptorium_sumergido", "vientre_de_jasconius",
                                            "danza_macabra",         "reloj_de_mayda",   "septima_ciudad",        "corazon_del_velo"};

std::vector<std::string> split(const std::string& text) {
    std::vector<std::string> out;
    std::stringstream stream(text);
    for (std::string part; std::getline(stream, part, ',');) out.push_back(part);
    return out;
}

std::vector<std::vector<std::string>> parties(const std::string& name) {
    const std::vector<std::vector<std::string>> alone = {{"warrior"}, {"mage"}, {"priest"}, {"rogue"}};
    const std::vector<std::string> five = {"warrior", "priest", "rogue", "mage", "mage"};
    if (name == "solo") return alone;
    if (name == "group") return {five};
    if (name == "all") {
        auto both = alone;
        both.push_back(five);
        return both;
    }
    return {split(name)};
}

int run(std::map<std::string, std::string> options) {
    const auto option = [&](const std::string& key, const std::string& fallback) {
        const auto it = options.find(key);
        return it == options.end() ? fallback : it->second;
    };
    const auto number = [&](const std::string& key, const char* fallback) { return std::atoi(option(key, fallback).c_str()); };
    const auto chosen = option("dungeon", "all");
    const auto dungeons = chosen == "all" ? kDungeons : split(chosen);
    const int first = number("first-seed", "1"), seeds = number("seeds", "1");
    bool all_finished = true;
    std::printf("%-24s %-9s %4s | %-32s %-4s %5s %6s %6s %6s %5s %5s %6s\n", "dungeon", "party", "seed", "boss", "won", "tries", "secs", "deaths",
                "boss%", "areas", "eaten", "lowest");
    for (const auto& dungeon : dungeons) {
        for (const auto& party : parties(option("party", "all"))) {
            for (int seed = first; seed < first + seeds; ++seed) {
                DungeonRunSetup setup;
                setup.dungeon = dungeon;
                for (const auto& name : party) {
                    if (!classes().contains(name)) throw std::runtime_error("there is no class " + name + " here (warrior, rogue, priest, mage)");
                    setup.classes.push_back(classes().at(name));
                }
                setup.seed = static_cast<std::uint64_t>(seed);
                setup.dodges = number("still", "0") == 0;
                setup.reaction_s = static_cast<float>(std::atof(option("reaction", "0.5").c_str()));
                setup.level = static_cast<std::uint8_t>(number("level", "0"));
                setup.only_boss = number("boss", "0");
                setup.max_attempts = number("attempts", "3");
                setup.data_dir = option("data", "");
                setup.verbose = number("verbose", "0") != 0;
                const auto result = tf::test::run_dungeon(setup);
                const std::string who = party.size() == 1 ? party[0] : "group" + std::to_string(party.size());
                if (!result.entered) std::printf("%-24s %-9s %4d | could not go in\n", dungeon.c_str(), who.c_str(), seed);
                for (const auto& boss : result.bosses) {
                    std::printf("%-24s %-9s %4d | %-32s %-4s %5d %6.0f %6d %5.0f%% %5d %5d %5.0f%%\n", dungeon.c_str(), who.c_str(), seed,
                                boss.name.c_str(), boss.won ? "yes" : "NO", boss.attempts, boss.seconds, boss.deaths, boss.health_left * 100,
                                boss.areas, boss.areas_eaten, boss.lowest_health * 100);
                    if (number("detail", "0") == 0) continue;
                    for (const auto& [what, damage] : boss.damage) {
                        std::printf("      %5.2f lives in %3d hits: %s\n", damage.health, damage.hits, what.c_str());
                    }
                    for (const auto& [spell, damage] : boss.dealt) {
                        std::printf("      deals %5.1f%% of the boss in %3d hits of spell %u\n", damage.health * 100, damage.hits, spell);
                    }
                }
                if (setup.only_boss == 0) {
                    std::printf("%-24s %-9s %4d | %s in %.0f min, %d groups, %d deaths to them, lowest %.0f%%", dungeon.c_str(), who.c_str(), seed,
                                result.finished ? "finished" : "NOT finished", result.seconds / 60, result.packs, result.pack_deaths,
                                result.pack_lowest_health * 100);
                    for (const auto& [what, times] : result.killed_by) std::printf(" [%d x %s]", times, what.c_str());
                    std::printf("\n");
                }
                std::fflush(stdout);
                all_finished = all_finished && result.finished;
            }
        }
    }
    return all_finished ? 0 : 1;
}

}  // namespace

int main(int argc, char** argv) {
    tf::log::init("dungeon_run", tf::log::Level::error, &std::cerr);
    std::map<std::string, std::string> options;
    for (int i = 1; i + 1 < argc; i += 2) options[std::string(argv[i]).substr(2)] = argv[i + 1];
    try {
        return run(std::move(options));
    } catch (const std::exception& e) {
        std::cerr << e.what() << "\n";
        return 2;
    }
}
