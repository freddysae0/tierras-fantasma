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
#include "game/systems/s22_worldgen/places.hpp"
#include "game/systems/s22_worldgen/worldgen_data.hpp"

#include <array>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace tf::worldgen {

constexpr std::uint32_t kContinentMapId = 0;  // v0.1: a single continent
constexpr float kPlaceMargin = 8.0f;  // how far from a plan place_at() can still find it
constexpr int kLevelGap = 2;           // between the bands of two zones you can walk between
constexpr float kRiverReach = 24.0f;   // tiles from the border where its river can still be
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
    explicit WorldGenerator(WorldgenData data, Places places = {});

    // Places regions, points of interest and the plans of the towns. False
    // (with `error`) if the seed cannot hold every start location or two plans
    // overlap: the server must not start with it.
    bool build_layout(std::string& error);

    const GeneratorSettings& settings() const { return data_.settings; }
    const TerrainCatalog& terrain() const { return data_.terrain; }
    std::uint64_t seed() const { return data_.settings.seed; }
    int map_tiles() const { return data_.settings.map_tiles(); }
    int map_chunks() const { return data_.settings.map_chunks; }
    bool chunk_in_map(std::int32_t cx, std::int32_t cy) const;
    bool tile_in_map(std::int64_t tx, std::int64_t ty) const;
    // Same for every chunk until players can change them (v0.2). After
    // build_layout() it also depends on every plan: a new house is a new version.
    std::uint32_t chunk_version() const { return chunk_version_; }

    // Terrain of one global corner: the plan stamped there or, if there is none,
    // the land. Without the marks of the points of interest (they never change
    // whether you can walk).
    CornerSample sample_corner(std::int32_t gx, std::int32_t gy) const;
    // With the ground of the places without a plan painted, as in the chunk.
    CornerSample ground_corner(std::int32_t gx, std::int32_t gy) const;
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

    // The place with that key, or nullptr.
    const PointOfInterest* place(std::string_view key) const;
    // The place whose plan covers (x, y), at most `margin` tiles away (up to kPlaceMargin).
    const PointOfInterest* place_at(float x, float y, float margin = 0.0f) const;
    // Global position of a mark of the plan of a place.
    std::optional<Position> mark(std::string_view place_key, std::string_view name) const;
    // Every mark of a place, by name (empty if it has no plan).
    std::vector<std::string> marks_of(std::string_view place_key) const;

    // Centre of the closest land tile in square rings of `step` tiles, up to
    // max_radius; with region_id != 0 the tile must be in that region.
    std::optional<Position> find_land_near(float x, float y, float max_radius, int step = 1,
                                           std::uint32_t region_id = 0) const;

private:
    struct Layers {
        float elevation, temperature, moisture;
        std::uint32_t zone_id = 0;  // of the drawn world
    };
    // A plan on the ground: its corner (0, 0) is the global corner (x0, y0).
    struct Stamp {
        std::shared_ptr<const Blueprint> plan;
        std::int32_t x0 = 0, y0 = 0;
        std::size_t poi = 0;  // index in pois_

        bool covers(float x, float y, float margin) const {
            return x >= static_cast<float>(x0) - margin && x < static_cast<float>(x0 + plan->width - 1) + margin &&
                   y >= static_cast<float>(y0) - margin && y < static_cast<float>(y0 + plan->height - 1) + margin;
        }
    };
    // One sample every kCoarse tiles: where there is land, roughly.
    struct CoarseLand {
        int side = 0;
        std::vector<bool> land;
        bool at(int i, int j) const { return i >= 0 && j >= 0 && i < side && j < side && land[static_cast<std::size_t>(j * side + i)]; }
    };
    CornerSample natural_corner(std::int32_t gx, std::int32_t gy) const;
    const std::vector<std::uint32_t>& stamps_near(std::int32_t gx, std::int32_t gy) const;
    std::uint8_t stamped_terrain(std::int32_t gx, std::int32_t gy) const;  // Blueprint::kKeep if none
    bool add_stamp(std::size_t poi, const PlaceDef& def, std::int32_t x, std::int32_t y, std::string& error);
    std::pair<std::int32_t, std::int32_t> capital_site(const RegionInfo& region, const Blueprint& plan,
                                                       const CoarseLand& coarse) const;
    bool place_structures(const CoarseLand& coarse, std::string& error);
    void move_graveyards_out_of_places();
    void level_zones();
    void level_drawn_zones();
    bool has_breach(const RegionInfo& region) const;
    bool check_object_count(std::string& error) const;
    std::uint32_t hash_layout() const;
    Layers layers_at(float x, float y) const;
    Layers drawn_layers_at(const Atlas& atlas, float x, float y) const;
    void find_frontiers();
    bool far_apart(const Atlas& atlas, int ai, int aj, int bi, int bj) const;  // two cells of the atlas
    float frontier_distance(float x, float y) const;
    void index_roads();
    float road_distance(float x, float y) const;  // to the closest road, if there is one near; else, far
    const Biome& biome_for(const Layers& layers) const;
    std::uint32_t region_id_of(int i, int j) const { return static_cast<std::uint32_t>(j * region_cells() + i + 1); }
    void region_seed(int i, int j, float& x, float& y) const;
    int region_cells() const;
    void apply_marks(ChunkData& chunk) const;
    void place_objects(ChunkData& chunk) const;

    WorldgenData data_;
    Places places_;
    std::uint32_t base_version_ = 0;  // seed, size and generator version
    std::uint32_t chunk_version_ = 0;
    // One seed per noise layer, derived from the world seed.
    std::uint32_t seed_warp_x_, seed_warp_y_, seed_continent_, seed_temperature_, seed_moisture_, seed_detail_,
        seed_river_, seed_regions_, seed_objects_, seed_decals_;
    std::vector<bool> frontiers_;  // by cell of the atlas: near a border that needs a river
    std::vector<RegionInfo> regions_;
    std::vector<PointOfInterest> pois_;
    std::vector<Stamp> stamps_;
    struct RoadPiece {
        float ax, ay, bx, by;
    };
    std::unordered_map<std::int64_t, std::vector<RoadPiece>> road_pieces_;  // by cy * map_chunks + cx
    std::vector<std::vector<std::uint32_t>> stamps_by_chunk_;  // index in stamps_, by cy * map_chunks + cx
    std::unordered_map<std::string, std::size_t> places_by_key_;  // index in pois_
    std::vector<std::int32_t> stamp_of_poi_;                      // index in stamps_ or -1, by index in pois_
};

}  // namespace tf::worldgen
