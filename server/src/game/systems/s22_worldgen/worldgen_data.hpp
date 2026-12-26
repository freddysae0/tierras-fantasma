// Data the generator reads (docs/sistemas/22-generacion-del-mundo.md, "Datos"):
// the shared terrain and object catalogues, the races (for start locations)
// and the generator parameters of server/data/s22_worldgen/worldgen.json.
#pragma once

#include "game/core/contracts/s22_terrain.hpp"
#include "game/core/entity.hpp"

#include <nlohmann/json.hpp>

#include <array>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace tf::worldgen {

constexpr int kChunkTiles = 64;                 // AGENTS.md, decision 9
constexpr int kChunkCorners = kChunkTiles + 1;  // 65 corners per side
constexpr std::size_t kCornerCount = static_cast<std::size_t>(kChunkCorners) * kChunkCorners;  // 4225

struct TerrainType {
    std::uint8_t id = 0;
    std::string code;
    bool walkable = true;
    bool water = false;  // codes starting with "water_"
    bool swim = false;   // "swim": true -> walkable water that slows you down (21)
};

// shared/data/terrain.json, indexed by id.
struct TerrainCatalog {
    std::array<TerrainType, 256> by_id{};
    std::array<bool, 256> exists{};

    bool walkable(std::uint8_t id) const { return by_id[id].walkable; }
    bool water(std::uint8_t id) const { return by_id[id].water; }
    bool swim(std::uint8_t id) const { return by_id[id].swim; }
    std::optional<std::uint8_t> find(const std::string& code) const;
};

struct ObjectChance {
    std::uint16_t kind = 0;
    std::uint32_t weight = 1;
};

struct Biome {
    std::uint8_t id = 0;
    std::string code;
    // Ranges on the three layers; the first biome whose ranges contain the sample wins.
    float elevation_min = -1.0f, elevation_max = 2.0f;
    float temperature_min = -1.0f, temperature_max = 2.0f;
    float moisture_min = -1.0f, moisture_max = 2.0f;
    std::uint8_t ground = 0;
    std::optional<std::uint8_t> secondary;  // patches where the detail noise > secondary_threshold
    float secondary_threshold = 1.0f;
    float object_density = 0.0f;  // probability of one object per 4 x 4 block
    std::vector<ObjectChance> objects;
    std::uint32_t total_weight = 0;
};

struct PoiMark {
    std::optional<std::uint8_t> terrain;  // painted on walkable land corners
    int radius = 0;                       // also the radius without objects (+2)
};

struct GeneratorSettings {
    std::uint32_t generator_version = 1;
    std::uint64_t seed = 1347;
    int map_chunks = 64;

    // Continent.
    float continent_scale = 0.0016f;
    int continent_octaves = 5;
    float warp_scale = 0.004f, warp_strength = 120.0f;
    float land_bias = 0.27f;
    float falloff_radius_x = 0.92f, falloff_radius_y = 0.78f, falloff_strength = 0.62f;

    // Climate.
    float temperature_scale = 0.002f, temperature_noise = 0.35f, altitude_cooling = 0.9f;
    float moisture_scale = 0.0035f, detail_scale = 0.09f;

    // Rivers.
    float river_scale = 0.0025f, river_width = 0.012f;
    std::uint8_t river_terrain = 1;
    float river_elevation_min = 0.49f, river_elevation_max = 0.66f;

    std::vector<Biome> biomes;

    // Regions.
    int region_cell_tiles = 256;
    float tiles_per_level = 40.0f;
    int max_level = 60;
    float contested_band_tiles = 320.0f;
    float seal_home_x = 0.18f, seal_home_y = 0.5f;  // fractions of the map
    float veil_home_x = 0.82f, veil_home_y = 0.5f;

    std::array<PoiMark, kPoiKindCount> marks{};  // indexed by PoiKind

    int map_tiles() const { return map_chunks * kChunkTiles; }
};

struct RaceStart {
    std::uint8_t race_id = 0;
    Faction faction = Faction::none;
};

struct WorldgenData {
    TerrainCatalog terrain;
    std::vector<std::uint16_t> object_kinds;  // ids of shared/data/world_objects.json
    std::vector<RaceStart> races;
    GeneratorSettings settings;
};

// Parses everything. On failure returns nullopt and writes the reason in `error`.
std::optional<WorldgenData> load_worldgen_data(const nlohmann::json& terrain_json, const nlohmann::json& objects_json,
                                               const nlohmann::json& characters_json, const nlohmann::json& worldgen_json,
                                               std::string& error);

// Reads a JSON file; nullopt (and `error`) if missing or invalid.
std::optional<nlohmann::json> read_json_file(const std::filesystem::path& path, std::string& error);

}  // namespace tf::worldgen
