// The designed places of the continent (docs/sistemas/22, "Lugares"; S1 and S2
// of odd/tasks/juego-completo.md): cities, towns, hamlets, camps, dungeon
// entrances and places of the story, on the real data and the real seed.
#include "game/systems/s22_worldgen/places.hpp"
#include "game/systems/s22_worldgen/tests/worldgen_test_helpers.hpp"
#include "tests/tf_test.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <functional>
#include <iostream>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

using namespace tf;
using namespace tf::worldgen;
using tf::test::TestWorld;
using tf::worldgen::test::terrain_of;

namespace {

const std::vector<std::string> kRaces = {"human", "dwarf", "elf", "gnome", "orc", "troll", "goblin", "undead"};
const std::vector<int> kLeveled = {20, 22, 24, 26, 28, 29, 40, 21, 23, 25, 27, 31, 33, 41};
const std::vector<int> kContested = {30, 32, 34, 36};

std::vector<std::string> numbered(const std::string& name, int count) {
    std::vector<std::string> out;
    for (int i = 1; i <= count; ++i) out.push_back(name + "_" + std::to_string(i));
    return out;
}

// The marks that content can count on in every place of a kind.
std::set<std::string> required_marks(PoiKind kind) {
    std::set<std::string> out;
    auto add = [&](const std::vector<std::string>& names) { out.insert(names.begin(), names.end()); };
    switch (kind) {
        case PoiKind::capital:
            add({"plaza", "inn", "bank", "flight", "graveyard", "forge", "anvil", "alembic", "gate_1"});
            add(numbered("vendor", 4));
            add(numbered("guard", 6));
            add(numbered("class", 10));
            add(numbered("prof", 6));
            add(numbered("quest", 6));
            break;
        case PoiKind::start_location:
            add({"plaza", "inn", "flight", "class_1", "gate_1", "gate_2", "graveyard"});
            add(numbered("vendor", 2));
            add(numbered("guard", 2));
            add(numbered("quest", 5));
            break;
        case PoiKind::town:
            add({"plaza", "inn", "flight"});
            add(numbered("vendor", 2));
            add(numbered("guard", 2));
            add(numbered("quest", 4));
            break;
        case PoiKind::hamlet:
        case PoiKind::camp:
            add({"plaza", "vendor_1"});
            add(numbered("guard", 2));
            add(numbered("quest", 3));
            break;
        case PoiKind::dungeon: add({"entrance"}); break;
        case PoiKind::landmark:
            add({"center", "quest_1"});
            add(numbered("spawn", 4));
            break;
        default: break;
    }
    return out;
}

// Every tile you can walk to from (x, y) without going more than `reach` tiles away.
std::set<std::pair<int, int>> walk_from(const ITerrain& terrain, const Position& from, int reach) {
    const int ox = static_cast<int>(from.x), oy = static_cast<int>(from.y);
    std::set<std::pair<int, int>> seen{{ox, oy}};
    std::vector<std::pair<int, int>> open{{ox, oy}};
    while (!open.empty()) {
        const auto [x, y] = open.back();
        open.pop_back();
        for (const auto& [nx, ny] : {std::pair{x + 1, y}, std::pair{x - 1, y}, std::pair{x, y + 1}, std::pair{x, y - 1}}) {
            if (std::abs(nx - ox) > reach || std::abs(ny - oy) > reach || seen.contains({nx, ny})) continue;
            if (!terrain.is_walkable(0, static_cast<float>(nx) + 0.5f, static_cast<float>(ny) + 0.5f)) continue;
            seen.insert({nx, ny});
            open.emplace_back(nx, ny);
        }
    }
    return seen;
}

// Fills the cache around a place, so that walking it does not sample the noise tile by tile.
void load_around(const WorldTerrain& terrain, const PointOfInterest& poi, int reach) {
    for (int cy = chunk_of(poi.y - static_cast<float>(reach)); cy <= chunk_of(poi.y + static_cast<float>(reach)); ++cy) {
        for (int cx = chunk_of(poi.x - static_cast<float>(reach)); cx <= chunk_of(poi.x + static_cast<float>(reach)); ++cx) terrain.chunk(cx, cy);
    }
}

}  // namespace

TF_TEST(worldgen_places_every_place_of_the_table_exists) {
    TestWorld tw({"s22_worldgen"});
    const WorldTerrain& terrain = terrain_of(tw);
    auto expect = [&](const std::string& key, PoiKind kind, Faction faction) {
        const auto place = terrain.place(key);
        if (!place) std::cout << "    missing place " << key << "\n";
        TF_CHECK(place.has_value());
        if (!place) return;
        TF_CHECK(place->kind == kind);
        TF_CHECK(place->faction == faction);
        TF_CHECK(!place->name.empty());
        TF_CHECK_EQ(place->key, key);
    };
    for (std::size_t i = 0; i < kRaces.size(); ++i) {
        const auto faction = i < 4 ? Faction::seal : Faction::veil;
        expect("start_" + kRaces[i], PoiKind::start_location, faction);
        expect("city_" + kRaces[i], PoiKind::capital, faction);
        TF_CHECK_EQ(terrain.place("city_" + kRaces[i])->race_id, static_cast<int>(i) + 1);
    }
    for (const int zone : kLeveled) {
        const auto faction = std::find(kLeveled.begin(), kLeveled.end(), zone) - kLeveled.begin() < 7 ? Faction::seal : Faction::veil;
        expect("town_" + std::to_string(zone), PoiKind::town, faction);
        expect("hamlet_" + std::to_string(zone), PoiKind::hamlet, faction);
    }
    for (const int zone : kContested) {
        expect("camp_" + std::to_string(zone) + "_seal", PoiKind::camp, Faction::seal);
        expect("camp_" + std::to_string(zone) + "_veil", PoiKind::camp, Faction::veil);
    }
    for (int n = 1; n <= 8; ++n) {
        expect("dungeon_" + std::to_string(n) + "_seal", PoiKind::dungeon, Faction::seal);
        expect("dungeon_" + std::to_string(n) + "_veil", PoiKind::dungeon, Faction::veil);
    }
    // 3 to 5 places of the story per zone.
    std::map<std::string, int> per_zone;
    for (const auto& poi : terrain.points_of_interest(0, PoiKind::landmark)) {
        ++per_zone[poi.key.substr(0, poi.key.find('_', 4))];  // "poi_20"
    }
    TF_CHECK_EQ(per_zone.size(), 8 + kLeveled.size() + kContested.size());
    for (const auto& [zone, count] : per_zone) TF_CHECK(count >= 3 && count <= 5);
    TF_CHECK(!terrain.place("city_nowhere").has_value());
}

// The ids are saved in the characters: what already existed keeps its number.
TF_TEST(worldgen_places_do_not_change_the_old_poi_ids) {
    TestWorld tw({"s22_worldgen"});
    const auto& pois = terrain_of(tw).generator().points_of_interest();
    TF_CHECK(pois.size() > 130);
    for (std::size_t i = 0; i < pois.size(); ++i) {
        TF_CHECK_EQ(pois[i].poi_id, i + 1);
        const bool old = pois[i].kind == PoiKind::start_location || pois[i].kind == PoiKind::capital ||
                         pois[i].kind == PoiKind::graveyard || pois[i].kind == PoiKind::breach;
        TF_CHECK(old == (i < 130));
    }
    for (std::size_t i = 0; i < 8; ++i) {
        TF_CHECK(pois[i].kind == PoiKind::start_location && pois[i].race_id == i + 1);
        TF_CHECK(pois[8 + i].kind == PoiKind::capital && pois[8 + i].race_id == i + 1);
    }
    // A few that never moved (values of the world before the places).
    TF_CHECK(pois[0].x == 584.5f && pois[0].y == 2088.5f && pois[0].region_id == 131);
    TF_CHECK(pois[4].x == 3224.5f && pois[4].y == 2184.5f && pois[4].region_id == 141);
    TF_CHECK_EQ(pois[8].region_id, 116u);
    TF_CHECK_EQ(pois[15].region_id, 174u);
}

// S1 and S2: you walk in, you reach every mark from the square, and you walk out.
TF_TEST(worldgen_places_are_walked_from_the_square_to_every_mark_and_out) {
    TestWorld tw({"s22_worldgen"});
    WorldTerrain& terrain = terrain_of(tw);
    const WorldGenerator& g = terrain.generator();
    int checked = 0;
    for (const auto& poi : g.points_of_interest()) {
        const auto marks = g.marks_of(poi.key);
        if (marks.empty()) continue;
        ++checked;
        for (const auto& name : required_marks(poi.kind)) {
            if (std::find(marks.begin(), marks.end(), name) == marks.end()) std::cout << "    " << poi.key << " has no " << name << "\n";
            TF_CHECK(std::find(marks.begin(), marks.end(), name) != marks.end());
        }
        const int reach = poi.kind == PoiKind::capital ? 72 : 44;
        load_around(terrain, poi, reach);
        const char* heart = poi.kind == PoiKind::dungeon ? "entrance" : poi.kind == PoiKind::landmark ? "center" : "plaza";
        const auto from = *terrain.mark(poi.key, heart);
        const auto seen = walk_from(terrain, from, reach);
        for (const auto& name : marks) {
            const auto at = *terrain.mark(poi.key, name);
            const bool reached = seen.contains({static_cast<int>(at.x), static_cast<int>(at.y)}) && terrain.is_dry_land(0, at.x, at.y);
            if (!reached) std::cout << "    cannot reach " << poi.key << "/" << name << "\n";
            TF_CHECK(reached);
            TF_CHECK(terrain.place_at(0, at.x, at.y)->key == poi.key);
        }
        // Out: some tile you reach is no longer in the plan, nor next to it.
        const bool out = std::any_of(seen.begin(), seen.end(), [&](const auto& tile) {
            return !terrain.place_at(0, static_cast<float>(tile.first) + 0.5f, static_cast<float>(tile.second) + 0.5f, 6.0f);
        });
        if (!out) std::cout << "    cannot leave " << poi.key << "\n";
        TF_CHECK(out);
    }
    TF_CHECK_EQ(checked, 8 + 8 + 28 + 8 + 16 + static_cast<int>(terrain.points_of_interest(0, PoiKind::landmark).size()));
}

// The first minutes of the game: a settlement around the point where each race
// appears, which does not move, with nothing standing on it.
TF_TEST(worldgen_places_every_race_begins_in_the_empty_square_of_its_settlement) {
    TestWorld tw({"s22_worldgen"});
    WorldTerrain& terrain = terrain_of(tw);
    const std::vector<std::pair<float, float>> points = {{584.5f, 2088.5f}, {616.5f, 1864.5f}, {504.5f, 2040.5f}, {744.5f, 2312.5f},
                                                         {3224.5f, 2184.5f}, {2984.5f, 1848.5f}, {3176.5f, 2488.5f}, {3176.5f, 1576.5f}};
    for (std::uint8_t race = 1; race <= 8; ++race) {
        const auto start = *terrain.start_location(race);
        TF_CHECK(start.x == points[race - 1u].first && start.y == points[race - 1u].second);
        const auto plaza = terrain.mark(start.key, "plaza");
        TF_CHECK(plaza && plaza->x == start.x && plaza->y == start.y);
        int around = 0, on_top = 0;
        for (int cy = chunk_of(start.y - 30.0f); cy <= chunk_of(start.y + 30.0f); ++cy) {
            for (int cx = chunk_of(start.x - 30.0f); cx <= chunk_of(start.x + 30.0f); ++cx) {
                for (const auto& object : terrain.chunk(cx, cy)->objects) {
                    if (std::hypot(object.x - start.x, object.y - start.y) < 3.0f) ++on_top;
                    const auto in = terrain.place_at(0, object.x, object.y);
                    if (in && in->key == start.key && object.kind >= 100 && object.kind < 200) ++around;
                }
            }
        }
        TF_CHECK_EQ(on_top, 0);
        TF_CHECK(around >= 7);  // houses
        // Whoever falls near home wakes up at home.
        const auto rest = terrain.mark(start.key, "graveyard");
        const auto graveyard = terrain.nearest_poi(0, PoiKind::graveyard, start.x, start.y, start.faction);
        TF_CHECK(rest && graveyard && graveyard->x == rest->x && graveyard->y == rest->y);
    }
}

// In a world nobody designed the settlement could fall in the sea: only the point.
TF_TEST(worldgen_places_other_worlds_keep_the_start_without_its_settlement) {
    TestWorld tw({"s22_worldgen"}, "Worldgen.Seed = 99\n");
    const WorldTerrain& terrain = terrain_of(tw);
    TF_CHECK(tw.installed_ok());
    const auto start = *terrain.start_location(1);
    TF_CHECK_EQ(start.key, std::string("start_human"));
    TF_CHECK(!terrain.mark("start_human", "plaza").has_value());
    TF_CHECK(!terrain.place_at(0, start.x, start.y).has_value());
    TF_CHECK(terrain.is_dry_land(0, start.x, start.y));
}

TF_TEST(worldgen_places_a_city_blocks_the_same_with_and_without_its_chunk) {
    TestWorld tw({"s22_worldgen"});
    WorldTerrain& terrain = terrain_of(tw);
    const auto city = *terrain.place("city_dwarf");
    const auto cx = chunk_of(city.x), cy = chunk_of(city.y);
    std::vector<bool> before, after;
    int walls = 0;
    auto walk = [&](std::vector<bool>& out) {
        for (int ty = 0; ty < kChunkTiles; ++ty) {
            for (int tx = 0; tx < kChunkTiles; ++tx) {
                out.push_back(terrain.is_walkable(0, static_cast<float>(cx * kChunkTiles + tx) + 0.5f, static_cast<float>(cy * kChunkTiles + ty) + 0.5f));
            }
        }
    };
    walk(before);
    TF_CHECK(terrain.cache().find(cx, cy) == nullptr);
    terrain.chunk(cx, cy);
    walk(after);
    for (const bool ok : after) walls += ok ? 0 : 1;
    TF_CHECK(before == after);
    TF_CHECK(walls > 200);  // Hondaveta is dug in the rock
}

TF_TEST(worldgen_places_keep_nature_out_and_bring_their_own_objects) {
    TestWorld tw({"s22_worldgen"});
    WorldTerrain& terrain = terrain_of(tw);
    const auto city = *terrain.place("city_human");
    int buildings = 0, wild_inside = 0;
    for (int cy = chunk_of(city.y - 40.0f); cy <= chunk_of(city.y + 40.0f); ++cy) {
        for (int cx = chunk_of(city.x - 44.0f); cx <= chunk_of(city.x + 44.0f); ++cx) {
            for (const auto& object : terrain.chunk(cx, cy)->objects) {
                const auto in = terrain.place_at(0, object.x, object.y);
                if (object.kind >= 100 && object.kind < 300) ++buildings;
                // Its plants are designed: always on its grass or in a garden, never in a street.
                if (object.kind < 10 && in) {
                    const auto& code = terrain.generator().terrain().by_id[terrain.at(0, object.x, object.y).tile].code;
                    wild_inside += code == "grass" || code == "farmland" ? 0 : 1;
                }
            }
        }
    }
    TF_CHECK(buildings >= 20);
    TF_CHECK_EQ(wild_inside, 0);
}

// Contract "Zonas": every region of the table belongs to its zone, with a level of its range.
TF_TEST(worldgen_places_zones_give_the_level_of_their_regions) {
    TestWorld tw({"s22_worldgen"});
    const WorldTerrain& terrain = terrain_of(tw);
    const std::map<std::uint32_t, std::pair<int, int>> range = {
        {20, {9, 18}},  {22, {17, 26}}, {24, {25, 33}}, {26, {32, 40}}, {28, {38, 46}}, {29, {45, 53}},
        {40, {51, 58}}, {21, {9, 18}},  {23, {17, 26}}, {25, {25, 33}}, {27, {32, 40}}, {31, {38, 46}},
        {33, {45, 53}}, {41, {51, 58}}, {30, {40, 50}}, {32, {46, 54}}, {34, {50, 58}}, {36, {56, 60}}};
    std::set<std::uint32_t> zones;
    for (const auto& region : terrain.regions(0)) {
        if (!region.land) continue;
        TF_CHECK(region.zone_id != 0);  // nobody's land has no creatures
        zones.insert(region.zone_id);
        if (region.zone_id <= 8) TF_CHECK_EQ(region.level, 1);
        if (region.zone_id >= 11 && region.zone_id <= 18) TF_CHECK_EQ(region.level, 5);
        const auto it = range.find(region.zone_id);
        if (it != range.end()) TF_CHECK(region.level >= it->second.first && region.level + 3 <= std::max(it->second.second, it->second.first + 3));
    }
    TF_CHECK_EQ(zones.size(), 8u + 8u + range.size());
    TF_CHECK_EQ(terrain.region(0, 148)->zone_id, 20u);
    TF_CHECK_EQ(terrain.region(0, 100)->level, 9);  // the closest one to home
    TF_CHECK_EQ(terrain.region(0, 57)->zone_id, 36u);
}

// Other worlds are not designed: no towns, but the cities are still there.
TF_TEST(worldgen_places_another_seed_only_has_the_capitals) {
    for (const char* seed : {"Worldgen.Seed = 1\n", "Worldgen.Seed = 99\n"}) {
        TestWorld tw({"s22_worldgen"}, seed);
        TF_CHECK(tw.installed_ok());
        WorldTerrain& terrain = terrain_of(tw);
        TF_CHECK(terrain.points_of_interest(0, PoiKind::town).empty());
        TF_CHECK(!terrain.place("town_20").has_value());
        for (const auto& race : kRaces) {
            const auto bank = terrain.mark("city_" + race, "bank");
            TF_CHECK(bank.has_value() && terrain.is_walkable(0, bank->x, bank->y));
        }
        for (const auto& region : terrain.regions(0)) TF_CHECK_EQ(region.zone_id, 0u);
    }
}

namespace {

// The real world with a change in its places.
std::optional<WorldGenerator> world_with(const std::function<void(Places&)>& change, std::string& error) {
    auto sources = load_world_sources(TF_SHARED_DIR "/data", TF_DATA_DIR, error);
    if (!sources) return std::nullopt;
    change(sources->places);
    std::optional<WorldGenerator> world(std::in_place, std::move(sources->data), std::move(sources->places));
    if (!world->build_layout(error)) return std::nullopt;
    return world;
}

}  // namespace

// The client keeps the chunks it has seen: a wall that moves has to be a new version.
TF_TEST(worldgen_places_a_change_in_a_plan_is_a_new_version_of_the_chunks) {
    std::string error;
    const auto same = world_with([](Places&) {}, error);
    const auto again = world_with([](Places&) {}, error);
    const auto moved = world_with(
        [](Places& p) {
            for (auto& place : p.places) {
                if (place.key != "poi_20_mirador_nao") continue;
                auto plan = std::make_shared<Blueprint>(*place.plan);
                plan->objects.front().x += 1.0f;
                place.plan = plan;
            }
        },
        error);
    TF_CHECK(same && again && moved);
    if (!same || !again || !moved) return;
    TF_CHECK_EQ(same->chunk_version(), again->chunk_version());
    TF_CHECK(same->chunk_version() != moved->chunk_version());
}

TF_TEST(worldgen_places_two_places_on_the_same_ground_do_not_load) {
    std::string error;
    const auto world = world_with(
        [](Places& p) {
            auto find = [&](const std::string& key) {
                return std::find_if(p.places.begin(), p.places.end(), [&](const PlaceDef& d) { return d.key == key; });
            };
            find("hamlet_20")->x = find("town_20")->x + 5;
            find("hamlet_20")->y = find("town_20")->y;
        },
        error);
    TF_CHECK(!world.has_value());
    TF_CHECK(error.find("hamlet_20") != std::string::npos && error.find("overlaps") != std::string::npos);
}

TF_TEST(worldgen_places_styles_fill_the_names_of_a_shared_plan) {
    const nlohmann::json plan = {{"legend", {{"H", {{"object", "build_{race}_inn"}}}}}, {"rows", {"{H}"}}};
    const auto out = apply_style(plan, {{"race", "elf"}});
    TF_CHECK_EQ(out["legend"]["H"]["object"].get<std::string>(), std::string("build_elf_inn"));
    TF_CHECK_EQ(out["rows"][0].get<std::string>(), std::string("{H}"));  // the drawing is not text
}

// The plans do not make a chunk dearer: same limit as worldgen_generator_chunk_cost.
TF_TEST(worldgen_places_city_chunk_cost) {
    TestWorld tw({"s22_worldgen"});
    const WorldTerrain& terrain = terrain_of(tw);
    const auto start = std::chrono::steady_clock::now();
    std::size_t most = 0;
    int chunks = 0;
    for (const auto& city : terrain.points_of_interest(0, PoiKind::capital)) {
        for (const float dx : {-20.0f, 20.0f}) {
            most = std::max(most, terrain.generator().generate_chunk(chunk_of(city.x + dx), chunk_of(city.y)).objects.size());
            ++chunks;
        }
    }
    const double avg_ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count() / chunks;
    std::cout << "    worldgen: " << avg_ms << " ms per city chunk (at most " << most << " objects)\n";
    TF_CHECK(avg_ms < 60.0);
    TF_CHECK(most <= 255);
}
