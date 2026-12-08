// The world generator (docs/sistemas/22-generacion-del-mundo.md): a pure,
// deterministic function from (seed, data) to terrain. It never touches the
// World; the cache and the terrain service sit on top of it.
//
// Coordinates: 1 unit = 1 tile. Tile (tx, ty) has its corners at (tx, ty),
// (tx + 1, ty), (tx, ty + 1) and (tx + 1, ty + 1). Chunk (cx, cy) covers the
// tiles [cx * 64, cx * 64 + 63] and stores the 65 x 65 corners around them,
// so the edge corners are shared with the neighbour chunk.
#pragma once

#include "game/core/contracts/s22_terrain.hpp"
#include "game/systems/s22_worldgen/worldgen_data.hpp"

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace tf::worldgen {

constexpr std::uint32_t kContinentMapId = 0;  // v0.1: a single continent
constexpr std::size_t kMaxObjectsPerChunk = 255;  // the protocol array has a u8 count

struct CornerSample {
    std::uint8_t terrain = 0;
    std::uint8_t biome = 0;
};

struct ChunkObject {
    std::uint16_t kind = 0;
    float x = 0.0f, y = 0.0f;  // global tile coordinates
};

struct ChunkData {
    std::uint32_t map_id = kContinentMapId;
    std::int32_t cx = 0, cy = 0;
    std::uint32_t version = 0;
    std::uint32_t decal_seed = 0;
    std::array<std::uint8_t, kCornerCount> corners{};  // terrain id, row by row
    std::array<std::uint8_t, kCornerCount> biomes{};   // biome id of each corner
    std::vector<ChunkObject> objects;

    // Local corner (0..64, 0..64).
    std::uint8_t corner(int i, int j) const { return corners[static_cast<std::size_t>(j * kChunkCorners + i)]; }
    std::uint8_t biome(int i, int j) const { return biomes[static_cast<std::size_t>(j * kChunkCorners + i)]; }
};

class WorldGenerator {
public:
    explicit WorldGenerator(WorldgenData data);

    // Places regions and points of interest. False (with `error`) if the seed
    // cannot hold every start location: the server must not start with it.
    bool build_layout(std::string& error);

    const GeneratorSettings& settings() const { return data_.settings; }
    const TerrainCatalog& terrain() const { return data_.terrain; }
    std::uint64_t seed() const { return data_.settings.seed; }
    int map_tiles() const { return data_.settings.map_tiles(); }
    int map_chunks() const { return data_.settings.map_chunks; }
    bool chunk_in_map(std::int32_t cx, std::int32_t cy) const;
    bool tile_in_map(std::int64_t tx, std::int64_t ty) const;
    // Same for every chunk until players can change them (v0.2).
    std::uint32_t chunk_version() const { return chunk_version_; }

    // Terrain of one global corner, before the marks of the points of interest.
    CornerSample sample_corner(std::int32_t gx, std::int32_t gy) const;
    // A tile is walkable when its 4 corners are walkable terrain.
    bool tile_walkable(std::int32_t tx, std::int32_t ty) const;
    // All 4 corners are swimmable water.
    bool tile_swim(std::int32_t tx, std::int32_t ty) const;
    // Walkable and without water corners (where places and objects go).
    bool tile_is_land(std::int32_t tx, std::int32_t ty) const;

    ChunkData generate_chunk(std::int32_t cx, std::int32_t cy) const;

    // Voronoi province of a position; 0 outside the map.
    std::uint32_t region_at(float x, float y) const;
    const std::vector<RegionInfo>& regions() const { return regions_; }
    const std::vector<PointOfInterest>& points_of_interest() const { return pois_; }

    // Centre of the closest land tile in square rings of `step` tiles, up to
    // max_radius; with region_id != 0 the tile must be in that region.
    std::optional<Position> find_land_near(float x, float y, float max_radius, int step = 1,
                                           std::uint32_t region_id = 0) const;

private:
    struct Layers {
        float elevation, temperature, moisture;
    };
    Layers layers_at(float x, float y) const;
    const Biome& biome_for(const Layers& layers) const;
    void region_seed(int i, int j, float& x, float& y) const;
    int region_cells() const;
    void apply_marks(ChunkData& chunk) const;
    void place_objects(ChunkData& chunk) const;
    bool near_poi(float x, float y, int extra) const;

    WorldgenData data_;
    std::uint32_t chunk_version_ = 0;
    // One seed per noise layer, derived from the world seed.
    std::uint32_t seed_warp_x_, seed_warp_y_, seed_continent_, seed_temperature_, seed_moisture_, seed_detail_,
        seed_river_, seed_regions_, seed_objects_, seed_decals_;
    std::vector<RegionInfo> regions_;
    std::vector<PointOfInterest> pois_;
};

}  // namespace tf::worldgen
