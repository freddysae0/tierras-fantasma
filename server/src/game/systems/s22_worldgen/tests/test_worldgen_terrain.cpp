// ITerrain of system 22: walkable tiles, regions and points of interest
// (docs/sistemas/22-generacion-del-mundo.md, R7-R14).
#include "game/systems/s22_worldgen/tests/worldgen_test_helpers.hpp"
#include "tests/tf_test.hpp"

#include <cmath>
#include <limits>
#include <set>

using namespace tf;
using namespace tf::worldgen;
using tf::test::TestWorld;
using tf::worldgen::test::terrain_of;

TF_TEST(worldgen_terrain_replaces_the_flat_terrain) {
    TestWorld tw({"s22_worldgen"}, "Worldgen.Seed = 99\nWorldgen.MapChunks = 64\n");
    TF_CHECK(tw.installed_ok());
    ITerrain* terrain = tw.world().services().get<ITerrain>();
    TF_CHECK(terrain != nullptr && dynamic_cast<WorldTerrain*>(terrain) != nullptr);
    TF_CHECK_EQ(terrain->seed(0), 99u);
    // The open sea of the map border is not walkable (the flat terrain said yes everywhere).
    TF_CHECK(!terrain->is_walkable(0, 10.5f, 10.5f));
}

TF_TEST(worldgen_terrain_walkable_needs_its_four_corners) {
    TestWorld tw({"s22_worldgen"});
    WorldTerrain& terrain = terrain_of(tw);
    const WorldGenerator& g = terrain.generator();
    const TerrainCatalog& catalog = g.terrain();

    // A chunk with a capital (marks) and, around the start of the search, coast.
    const auto capital = terrain.points_of_interest(0, PoiKind::capital).front();
    const auto cx = chunk_of(capital.x);
    const auto cy = chunk_of(capital.y);

    // First without the chunk in cache (generator path), then with it.
    std::vector<bool> before;
    for (int ty = 0; ty < kChunkTiles; ++ty) {
        for (int tx = 0; tx < kChunkTiles; ++tx) {
            before.push_back(terrain.is_walkable(0, static_cast<float>(cx * kChunkTiles + tx) + 0.5f,
                                                 static_cast<float>(cy * kChunkTiles + ty) + 0.5f));
        }
    }
    TF_CHECK(terrain.cache().find(cx, cy) == nullptr);  // asking did not fill the cache
    auto chunk = terrain.chunk(cx, cy);
    bool same = true;
    bool rule_holds = true;
    for (int ty = 0; ty < kChunkTiles; ++ty) {
        for (int tx = 0; tx < kChunkTiles; ++tx) {
            const float x = static_cast<float>(cx * kChunkTiles + tx) + 0.3f;
            const float y = static_cast<float>(cy * kChunkTiles + ty) + 0.9f;
            const bool walkable = terrain.is_walkable(0, x, y);
            same = same && walkable == before[static_cast<std::size_t>(ty * kChunkTiles + tx)];
            const bool four = catalog.walkable(chunk->corner(tx, ty)) && catalog.walkable(chunk->corner(tx + 1, ty)) &&
                              catalog.walkable(chunk->corner(tx, ty + 1)) && catalog.walkable(chunk->corner(tx + 1, ty + 1));
            rule_holds = rule_holds && walkable == four && terrain.at(0, x, y).walkable == four;
        }
    }
    TF_CHECK(same);
    TF_CHECK(rule_holds);
    TF_CHECK(terrain.is_walkable(0, capital.x, capital.y));
    TF_CHECK_EQ(catalog.by_id[terrain.at(0, capital.x, capital.y).tile].code, std::string("cobble"));

    // One deep-water corner is enough to block a tile: find a coast tile.
    bool found_mixed = false;
    for (int x = g.map_tiles() / 2; x > 0 && !found_mixed; --x) {
        const int y = g.map_tiles() / 2;
        int deep = 0;
        for (int j = 0; j <= 1; ++j) {
            for (int i = 0; i <= 1; ++i) deep += catalog.walkable(g.sample_corner(x + i, y + j).terrain) ? 0 : 1;
        }
        if (deep > 0 && deep < 4) {
            found_mixed = true;
            TF_CHECK(!terrain.is_walkable(0, static_cast<float>(x) + 0.5f, static_cast<float>(y) + 0.5f));
        }
    }
    TF_CHECK(found_mixed);
}

TF_TEST(worldgen_terrain_outside_the_map_is_not_walkable) {
    TestWorld tw({"s22_worldgen"});
    WorldTerrain& terrain = terrain_of(tw);
    const auto start = *terrain.start_location(1);
    TF_CHECK(terrain.is_walkable(0, start.x, start.y));
    TF_CHECK(!terrain.is_walkable(1, start.x, start.y));  // no other map in v0.1
    TF_CHECK(!terrain.is_walkable(0, -0.5f, 10.0f));
    TF_CHECK(!terrain.is_walkable(0, 10.0f, 1e9f));
    TF_CHECK(!terrain.is_walkable(0, std::numeric_limits<float>::quiet_NaN(), 10.0f));
    TF_CHECK_EQ(terrain.at(0, -5.0f, -5.0f).region_id, 0u);
    TF_CHECK(terrain.at(0, 10.5f, 10.5f).water);  // deep sea at the border
}

TF_TEST(worldgen_layout_regions_are_voronoi_provinces) {
    TestWorld tw({"s22_worldgen"});
    WorldTerrain& terrain = terrain_of(tw);
    const auto regions = terrain.regions(0);
    TF_CHECK_EQ(regions.size(), 4096u);  // 64 x 64 cells of 256 tiles
    std::size_t land = 0;
    bool centres_ok = true;
    bool levels_ok = true;
    for (const auto& region : regions) {
        levels_ok = levels_ok && region.level >= 1 && region.level <= 60;
        if (!region.land) continue;
        ++land;
        centres_ok = centres_ok && terrain.is_walkable(0, region.center_x, region.center_y) &&
                     terrain.at(0, region.center_x, region.center_y).region_id == region.region_id;
    }
    TF_CHECK(land >= 800);
    TF_CHECK(centres_ok);
    TF_CHECK(levels_ok);
    TF_CHECK_EQ(terrain.region(0, 17)->region_id, 17u);
    TF_CHECK(!terrain.region(0, 0).has_value());
    TF_CHECK(!terrain.region(0, 4097).has_value());

    // Levels grow away from home: the farthest land region is harder than a start region.
    std::uint8_t max_level = 0;
    for (const auto& region : regions) {
        if (region.land && region.level > max_level) max_level = region.level;
    }
    TF_CHECK(max_level >= 56);
}

TF_TEST(worldgen_layout_start_locations_and_capitals_per_race) {
    TestWorld tw({"s22_worldgen"});
    WorldTerrain& terrain = terrain_of(tw);
    TF_CHECK_EQ(terrain.points_of_interest(0, PoiKind::start_location).size(), 8u);
    TF_CHECK_EQ(terrain.points_of_interest(0, PoiKind::capital).size(), 8u);
    for (std::uint8_t race = 1; race <= 8; ++race) {
        auto start = terrain.start_location(race);
        TF_CHECK(start.has_value());
        if (!start) continue;
        const Faction faction = race <= 4 ? Faction::seal : Faction::veil;  // shared/data/characters.json
        TF_CHECK(start->faction == faction);
        TF_CHECK(terrain.is_walkable(0, start->x, start->y));
        TF_CHECK(terrain.region(0, start->region_id)->faction == faction);
        TF_CHECK_EQ(terrain.region(0, start->region_id)->level, 1);
        // The Seal starts in the west, the Veil in the east.
        const float half = static_cast<float>(terrain.generator().map_tiles()) / 2.0f;
        TF_CHECK(faction == Faction::seal ? start->x < half : start->x > half);
    }
    TF_CHECK(!terrain.start_location(99).has_value());
}

TF_TEST(worldgen_layout_graveyards_and_breaches) {
    TestWorld tw({"s22_worldgen"});
    WorldTerrain& terrain = terrain_of(tw);
    std::size_t land = 0;
    std::set<std::uint32_t> disputed, open;
    for (const auto& region : terrain.regions(0)) {
        land += region.land ? 1 : 0;
        if (region.land && region.faction == Faction::none) disputed.insert(region.zone_id);
    }
    const auto graveyards = terrain.points_of_interest(0, PoiKind::graveyard);
    const auto breaches = terrain.points_of_interest(0, PoiKind::breach);
    TF_CHECK_EQ(graveyards.size(), land);
    TF_CHECK_EQ(breaches.size(), 2 * disputed.size());
    TF_CHECK(!breaches.empty());
    for (const auto& g : graveyards) TF_CHECK(terrain.is_walkable(0, g.x, g.y));
    for (const auto& b : breaches) {
        open.insert(terrain.region(0, b.region_id)->zone_id);
        TF_CHECK_EQ(terrain.generator().terrain().by_id[terrain.at(0, b.x, b.y).tile].code, std::string("breach_ground"));
    }

    TF_CHECK(open == disputed);  // no disputed zone without one

    // The graveyard for a Seal corpse is never a Veil one.
    const auto veil_start = *terrain.start_location(5);
    const auto nearest = terrain.nearest_poi(0, PoiKind::graveyard, veil_start.x, veil_start.y, Faction::seal);
    TF_CHECK(nearest.has_value() && nearest->faction != Faction::veil);
    const auto own = terrain.nearest_poi(0, PoiKind::graveyard, veil_start.x, veil_start.y, Faction::veil);
    TF_CHECK(own.has_value() && own->region_id == veil_start.region_id);
}

TF_TEST(worldgen_layout_is_deterministic_and_find_walkable_near_works) {
    TestWorld a({"s22_worldgen"});
    TestWorld b({"s22_worldgen"});
    const auto& pa = terrain_of(a).generator().points_of_interest();
    const auto& pb = terrain_of(b).generator().points_of_interest();
    TF_CHECK_EQ(pa.size(), pb.size());
    bool same = pa.size() == pb.size();
    for (std::size_t i = 0; same && i < pa.size(); ++i) {
        same = pa[i].x == pb[i].x && pa[i].y == pb[i].y && pa[i].kind == pb[i].kind && pa[i].region_id == pb[i].region_id;
    }
    TF_CHECK(same);

    WorldTerrain& terrain = terrain_of(a);
    const auto start = *terrain.start_location(1);
    auto spot = terrain.find_walkable_near(0, start.x + 0.2f, start.y, 10.0f);
    TF_CHECK(spot.has_value() && terrain.is_walkable(0, spot->x, spot->y));
    TF_CHECK(!terrain.find_walkable_near(0, 5.0f, 5.0f, 3.0f).has_value());  // open sea
}
