// Generator of system 22: determinism, seams, valid data, shape and cost
// (docs/sistemas/22-generacion-del-mundo.md, R1-R6).
#include "game/systems/s22_worldgen/tests/worldgen_test_helpers.hpp"
#include "game/core/content.hpp"
#include "tests/tf_test.hpp"

#include <chrono>
#include <cstdlib>
#include <iostream>
#include <set>

using namespace tf;
using namespace tf::worldgen;
using tf::test::TestWorld;
using tf::worldgen::test::same_chunk;
using tf::worldgen::test::terrain_of;

TF_TEST(worldgen_generator_same_seed_same_bytes) {
    TestWorld a({"s22_worldgen"});
    TestWorld b({"s22_worldgen"});
    TF_CHECK(a.installed_ok() && b.installed_ok());
    const WorldGenerator& ga = terrain_of(a).generator();
    const WorldGenerator& gb = terrain_of(b).generator();
    for (const auto& [cx, cy] : {std::pair{32, 32}, std::pair{20, 31}, std::pair{0, 0}, std::pair{45, 28}}) {
        TF_CHECK(same_chunk(ga.generate_chunk(cx, cy), gb.generate_chunk(cx, cy)));
    }
    // Generating twice in the same world gives the same bytes too.
    TF_CHECK(same_chunk(ga.generate_chunk(32, 32), ga.generate_chunk(32, 32)));
}

TF_TEST(worldgen_generator_other_seed_other_world) {
    TestWorld a({"s22_worldgen"});
    TestWorld b({"s22_worldgen"}, "Worldgen.Seed = 7\n");
    const WorldGenerator& ga = terrain_of(a).generator();
    const WorldGenerator& gb = terrain_of(b).generator();
    TF_CHECK_EQ(gb.seed(), 7u);
    TF_CHECK(ga.chunk_version() != gb.chunk_version());  // the client cache is invalidated
    TF_CHECK(ga.generate_chunk(32, 32).corners != gb.generate_chunk(32, 32).corners);
}

TF_TEST(worldgen_generator_chunk_edges_are_shared) {
    TestWorld tw({"s22_worldgen"});
    const WorldGenerator& g = terrain_of(tw).generator();
    const ChunkData left = g.generate_chunk(31, 32);
    const ChunkData right = g.generate_chunk(32, 32);
    const ChunkData below = g.generate_chunk(31, 33);
    bool same_column = true;
    bool same_row = true;
    for (int k = 0; k < kChunkCorners; ++k) {
        same_column = same_column && left.corner(kChunkTiles, k) == right.corner(0, k);
        same_row = same_row && left.corner(k, kChunkTiles) == below.corner(k, 0);
    }
    TF_CHECK(same_column);
    TF_CHECK(same_row);
}

TF_TEST(worldgen_generator_valid_ids_objects_and_ocean_border) {
    TestWorld tw({"s22_worldgen"});
    const WorldGenerator& g = terrain_of(tw).generator();
    const TerrainCatalog& catalog = g.terrain();

    const ChunkData corner_chunk = g.generate_chunk(0, 0);
    bool all_deep = true;
    for (auto id : corner_chunk.corners) all_deep = all_deep && catalog.by_id[id].code == "water_deep";
    TF_CHECK(all_deep);  // R5: the continent is an island
    TF_CHECK(corner_chunk.objects.empty());

    // The generator scatters the vegetation of each biome (9 kinds and the ones that came later).
    const auto objects = ContentStore(TF_SHARED_DATA_DIR).load("world_objects.json");
    TF_CHECK(objects.has_value());
    if (!objects) return;
    std::set<std::uint16_t> known;
    for (const auto& object : objects->at("objects")) known.insert(object.at("id").get<std::uint16_t>());

    std::size_t objects_seen = 0;
    for (int cy = 26; cy <= 38; cy += 3) {
        for (int cx = 14; cx <= 50; cx += 4) {
            const ChunkData chunk = g.generate_chunk(cx, cy);
            bool ids_ok = true;
            for (auto id : chunk.corners) ids_ok = ids_ok && catalog.exists[id];
            TF_CHECK(ids_ok);
            TF_CHECK(chunk.objects.size() <= kMaxObjectsPerChunk);
            for (const ChunkObject& object : chunk.objects) {
                TF_CHECK(chunk_of(object.x) == cx && chunk_of(object.y) == cy);
                if (g.place_at(object.x, object.y)) continue;  // furniture of a plan, checked when it is read
                ++objects_seen;
                TF_CHECK(known.contains(object.kind));
                const int li = static_cast<int>(object.x) - cx * kChunkTiles;
                const int lj = static_cast<int>(object.y) - cy * kChunkTiles;
                for (int j = 0; j <= 1; ++j) {
                    for (int i = 0; i <= 1; ++i) {
                        const auto t = chunk.corner(li + i, lj + j);
                        TF_CHECK(catalog.walkable(t) && !catalog.water(t));
                    }
                }
            }
        }
    }
    TF_CHECK(objects_seen > 100);  // there are trees and rocks
}

namespace {
bool env_set(const char* name) {
#ifdef _MSC_VER
    char* value = nullptr;
    std::size_t length = 0;
    const bool set = _dupenv_s(&value, &length, name) == 0 && value != nullptr;
    std::free(value);
    return set;
#else
    return std::getenv(name) != nullptr;
#endif
}
}  // namespace

// A coarse look at the whole continent: land, sea and several biomes.
// TF_WORLDGEN_DUMP=1 prints it as ASCII (one character per 32 x 32 tiles).
TF_TEST(worldgen_generator_continent_shape) {
    TestWorld tw({"s22_worldgen"});
    const WorldGenerator& g = terrain_of(tw).generator();
    const TerrainCatalog& catalog = g.terrain();
    const bool dump = env_set("TF_WORLDGEN_DUMP");
    std::set<int> biomes;
    int land = 0;
    int total = 0;
    for (int y = 0; y < g.map_tiles(); y += 32) {
        std::string line;
        for (int x = 0; x < g.map_tiles(); x += 32) {
            const CornerSample s = g.sample_corner(x, y);
            ++total;
            const bool is_land = catalog.walkable(s.terrain) && !catalog.water(s.terrain);
            if (is_land) {
                ++land;
                biomes.insert(s.biome);
            }
            if (dump) line += catalog.water(s.terrain) ? (catalog.walkable(s.terrain) ? '~' : ' ') : static_cast<char>('a' + s.biome);
        }
        if (dump) std::cout << line << "\n";
    }
    const double land_share = static_cast<double>(land) / total;
    if (dump) std::cout << "land " << land_share << " biomes " << biomes.size() << "\n";
    TF_CHECK(land_share > 0.2 && land_share < 0.7);
    TF_CHECK(biomes.size() >= 5);
}

// R6: a chunk costs a few milliseconds (Debug build; Release is several times faster).
TF_TEST(worldgen_generator_chunk_cost) {
    TestWorld tw({"s22_worldgen"});
    const WorldGenerator& g = terrain_of(tw).generator();
    constexpr int kChunks = 9;
    const auto start = std::chrono::steady_clock::now();
    std::size_t sink = 0;
    for (int i = 0; i < kChunks; ++i) sink += g.generate_chunk(30 + i % 3, 30 + i / 3).objects.size();
    const auto total = std::chrono::steady_clock::now() - start;
    const double avg_ms = std::chrono::duration<double, std::milli>(total).count() / kChunks;
    std::cout << "    worldgen: " << avg_ms << " ms per chunk (" << sink << " objects)\n";
    TF_CHECK(avg_ms < 60.0);
}
