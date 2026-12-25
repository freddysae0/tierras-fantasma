// Where the creatures of the starting zones stand in the real world (S5 and S19
// of odd/tasks/calidad-del-juego.md): NPCs on dry land you can walk to, land
// animals never in the water unless they are chasing someone. And NPCs apart from
// the new player and from each other (S28).
#include "game/core/contracts/s08_creatures.hpp"
#include "game/core/game_events.hpp"
#include "game/systems/s08_creatures/creatures.hpp"
#include "game/systems/s22_worldgen/tests/worldgen_test_helpers.hpp"
#include "tests/tf_test.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <deque>
#include <iostream>
#include <map>
#include <set>
#include <string>
#include <utility>

using namespace tf;
using namespace std::chrono_literals;
using tf::test::TestWorld;
using tf::worldgen::test::terrain_of;

namespace {

using Tile = std::pair<int, int>;

Tile tile_of(float x, float y) { return {static_cast<int>(std::floor(x)), static_cast<int>(std::floor(y))}; }

// Tiles reached from `from` walking over dry land, until every goal is found
// or the walk leaves the neighbourhood.
std::set<Tile> walk(const worldgen::WorldGenerator& world, Tile from, std::set<Tile> goals, int max_distance) {
    std::set<Tile> seen{from};
    std::deque<Tile> queue{from};
    goals.erase(from);
    while (!queue.empty() && !goals.empty()) {
        const auto [x, y] = queue.front();
        queue.pop_front();
        for (const Tile next : {Tile{x + 1, y}, Tile{x - 1, y}, Tile{x, y + 1}, Tile{x, y - 1}}) {
            if (std::abs(next.first - from.first) > max_distance || std::abs(next.second - from.second) > max_distance) continue;
            if (seen.contains(next) || !world.tile_is_land(next.first, next.second)) continue;
            seen.insert(next);
            goals.erase(next);
            queue.push_back(next);
        }
    }
    return seen;
}

void check_starting_zones(const std::string& config) {
    TestWorld tw({"s08_creatures", "s22_worldgen"}, config);
    TF_CHECK(tw.installed_ok());
    const auto& terrain = terrain_of(tw);
    const auto& world = terrain.generator();
    const auto& creatures = *static_cast<s08::CreaturesService*>(tw.world().services().get<ICreatures>());
    const auto points = creatures.generate_spawn_points();

    for (std::uint8_t race = 1; race <= 8; ++race) {
        const auto start = terrain.start_location(race);
        TF_CHECK(start.has_value());
        if (!start) continue;
        // A starting zone is the region of the start location (zones.json) and its
        // whole settlement, which may reach the next region.
        std::set<Tile> goals;
        std::vector<const s08::SpawnPoint*> npcs;
        int wet_animals = 0;
        for (const auto& point : points) {
            const auto place = terrain.place_at(0, point.position.x, point.position.y);
            const auto region = place ? place->region_id : world.region_at(point.position.x, point.position.y);
            if (region != start->region_id) continue;
            const Tile tile = tile_of(point.position.x, point.position.y);
            if (creatures.info(point.entry)->npc_flags == 0) {
                if (!world.tile_is_land(tile.first, tile.second)) {
                    std::cerr << config << " race " << int(race) << ": " << creatures.info(point.entry)->name << " in water\n";
                    ++wet_animals;
                }
                continue;
            }
            npcs.push_back(&point);
            goals.insert(tile);
        }
        TF_CHECK_EQ(wet_animals, 0);
        TF_CHECK(npcs.size() >= 3);  // vendor, trainer and flight master
        const auto reached = walk(world, tile_of(start->x, start->y), goals, 300);
        for (const auto* npc : npcs) {
            const Tile tile = tile_of(npc->position.x, npc->position.y);
            const bool dry = world.tile_is_land(tile.first, tile.second);
            if (!dry || !reached.contains(tile)) {
                std::cerr << config << " race " << int(race) << ": " << creatures.info(npc->entry)->name << " at "
                          << npc->position.x << "," << npc->position.y << " start " << start->x << "," << start->y
                          << (dry ? " unreachable" : " in water") << "\n";
            }
            TF_CHECK(terrain.is_walkable(0, npc->position.x, npc->position.y));
            TF_CHECK(dry);
            TF_CHECK(reached.contains(tile));
        }
    }
}

}  // namespace

TF_TEST(creatures_of_the_starting_zones_appear_on_dry_land) {
    check_starting_zones("Worldgen.Seed = 1347\n");  // the world we play
}

TF_TEST(creatures_appear_on_dry_land_with_other_seeds) {
    check_starting_zones("Worldgen.Seed = 1\n");
    check_starting_zones("Worldgen.Seed = 99\n");
}

// S28: a new player does not appear on top of an NPC, nor two NPCs together.
// Distances between centres, for every NPC around, also those of the next region.
TF_TEST(creatures_npcs_leave_room_around_the_start_and_each_other) {
    for (const std::string seed : {"1347", "1", "99"}) {
        TestWorld tw({"s08_creatures", "s22_worldgen"}, "Worldgen.Seed = " + seed + "\n");
        const auto& terrain = terrain_of(tw);
        const auto& creatures = *static_cast<s08::CreaturesService*>(tw.world().services().get<ICreatures>());
        std::vector<s08::SpawnPoint> npcs;
        for (const auto& point : creatures.generate_spawn_points()) {
            if (creatures.info(point.entry)->npc_flags != 0) npcs.push_back(point);
        }
        auto name = [&](const s08::SpawnPoint& npc) { return creatures.info(npc.entry)->name; };
        auto distance = [](const s08::SpawnPoint& npc, float x, float y) {
            return std::hypot(npc.position.x - x, npc.position.y - y);
        };
        for (std::uint8_t race = 1; race <= 8; ++race) {
            const auto start = *terrain.start_location(race);
            int on_the_player = 0, together = 0, around = 0;
            for (std::size_t i = 0; i < npcs.size(); ++i) {
                const float to_start = distance(npcs[i], start.x, start.y);
                if (to_start > 32.0f) continue;
                ++around;
                if (to_start < 3.0f) {
                    ++on_the_player;
                    std::cerr << "seed " << seed << " race " << int(race) << ": " << name(npcs[i]) << " at " << to_start
                              << " of the start\n";
                }
                for (std::size_t j = 0; j < npcs.size(); ++j) {
                    if (i == j || distance(npcs[i], npcs[j].position.x, npcs[j].position.y) >= 2.0f) continue;
                    ++together;
                    std::cerr << "seed " << seed << " race " << int(race) << ": " << name(npcs[i]) << " next to "
                              << name(npcs[j]) << "\n";
                }
            }
            TF_CHECK(around >= 3);
            TF_CHECK_EQ(on_the_player, 0);
            TF_CHECK_EQ(together, 0);
        }
    }
}

// The people of the starting settlements stand at the marks of their plan.
TF_TEST(creatures_of_the_starting_settlements_stand_at_their_marks) {
    TestWorld tw({"s08_creatures", "s22_worldgen"});
    const auto& terrain = terrain_of(tw);
    const auto& creatures = *static_cast<s08::CreaturesService*>(tw.world().services().get<ICreatures>());
    const auto points = creatures.generate_spawn_points();
    for (std::uint8_t race = 1; race <= 8; ++race) {
        const auto start = *terrain.start_location(race);
        const bool seal = race <= 4;
        for (const auto& [entry, mark] : {std::pair<std::uint32_t, const char*>{seal ? 102u : 112u, "vendor_1"},
                                          std::pair<std::uint32_t, const char*>{seal ? 104u : 114u, "class_1"},
                                          std::pair<std::uint32_t, const char*>{130u, "flight"}}) {
            const auto at = terrain.mark(start.key, mark);
            TF_CHECK(at.has_value());
            if (!at) continue;
            const auto here = std::count_if(points.begin(), points.end(), [&, entry = entry](const s08::SpawnPoint& p) {
                return p.entry == entry && p.position.x == at->x && p.position.y == at->y;
            });
            TF_CHECK_EQ(here, 1);
        }
        // And the wild creatures of the first quests are still close, outside.
        std::map<std::string, int> wild;
        for (const auto& p : points) {
            const float d = std::hypot(p.position.x - start.x, p.position.y - start.y);
            if (creatures.info(p.entry)->npc_flags != 0 || d > 120.0f) continue;
            const auto inside = terrain.place_at(0, p.position.x, p.position.y);
            const auto flags = creatures.info(p.entry)->flags_extra;
            const bool harmless = (flags & (static_cast<std::uint32_t>(CreatureFlagExtra::civilian) |
                                            static_cast<std::uint32_t>(CreatureFlagExtra::critter))) != 0;
            // The places of the story have their enemies; the others, only neighbours and animals.
            const bool fine = !inside || inside->kind == PoiKind::landmark || harmless;
            if (!fine) std::cerr << "race " << int(race) << ": creature " << p.entry << " in " << inside->key << "\n";
            TF_CHECK(fine);
            if (d <= 80.0f) ++wild[p.entry <= 3 ? "to_kill" : "other"];
        }
        std::cout << "    race " << int(race) << ": " << wild["to_kill"] << " to kill, " << wild["other"] << " others\n";
        TF_CHECK(wild["to_kill"] >= 8);
    }
}

// Two minutes of life in the 8 zones with a player in each (asleep creatures
// do not move). Level 60: too high for anything to chase them.
TF_TEST(creatures_wander_without_entering_the_water) {
    TestWorld tw({"s08_creatures", "s21_movement", "s22_worldgen"});
    const auto& terrain = terrain_of(tw);
    const auto& world = terrain.generator();
    for (std::uint8_t race = 1; race <= 8; ++race) {
        const auto start = *terrain.start_location(race);
        auto client = tw.connect();
        Player& player = tw.spawn_player(client, {.name = "Player" + std::string(1, static_cast<char>('A' + race)),
                                                  .race_id = race,
                                                  .level = 60,
                                                  .position = {0, start.x, start.y, Facing::south},
                                                  .account_id = race});
        tw.world().events().publish(PlayerEnteredWorld{player.guid(), false});
    }
    std::set<std::uint64_t> wet;
    std::set<std::uint64_t> walkers;
    std::map<std::uint64_t, Position> before;
    for (int step = 0; step < 480; ++step) {
        tw.tick(250ms);
        tw.world().for_each_creature([&](Creature& c) {
            const auto* state = c.get<s08::CreatureState>();
            if (!state || state->state != s08::AiState::idle) return;
            auto [it, first] = before.try_emplace(c.guid().raw, c.position);
            if (!first && (it->second.x != c.position.x || it->second.y != c.position.y)) walkers.insert(c.guid().raw);
            const Tile tile = tile_of(c.position.x, c.position.y);
            if (!world.tile_is_land(tile.first, tile.second) && wet.insert(c.guid().raw).second) {
                std::cerr << state->tmpl->info.name << " in water at " << c.position.x << "," << c.position.y << "\n";
            }
        });
    }
    TF_CHECK(walkers.size() >= 20);  // they do walk about
    TF_CHECK_EQ(wet.size(), 0u);
}
