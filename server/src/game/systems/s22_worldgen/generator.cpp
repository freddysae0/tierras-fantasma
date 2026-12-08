#include "game/systems/s22_worldgen/generator.hpp"

#include "game/systems/s22_worldgen/noise.hpp"

#include <algorithm>
#include <cmath>

namespace tf::worldgen {

namespace {

// Salts that give each noise layer its own seed. Changing one changes the
// world: bump generator_version in worldgen.json if you do.
enum Salt : std::uint32_t {
    kSaltWarpX = 1, kSaltWarpY, kSaltContinent, kSaltTemperature, kSaltMoisture, kSaltDetail,
    kSaltRiver, kSaltRegions, kSaltObjects, kSaltDecals, kSaltVersion,
};

float clamp01(float v) { return std::clamp(v, 0.0f, 1.0f); }

// Value-noise fbm sits mostly in [0.3, 0.7]; spread it over [0, 1].
float stretch(float v) { return clamp01((v - 0.5f) * 1.8f + 0.5f); }

float distance(float ax, float ay, float bx, float by) {
    const float dx = ax - bx;
    const float dy = ay - by;
    return std::sqrt(dx * dx + dy * dy);
}

}  // namespace

WorldGenerator::WorldGenerator(WorldgenData data) : data_(std::move(data)) {
    const std::uint64_t seed = data_.settings.seed;
    seed_warp_x_ = mix_seed(seed, kSaltWarpX);
    seed_warp_y_ = mix_seed(seed, kSaltWarpY);
    seed_continent_ = mix_seed(seed, kSaltContinent);
    seed_temperature_ = mix_seed(seed, kSaltTemperature);
    seed_moisture_ = mix_seed(seed, kSaltMoisture);
    seed_detail_ = mix_seed(seed, kSaltDetail);
    seed_river_ = mix_seed(seed, kSaltRiver);
    seed_regions_ = mix_seed(seed, kSaltRegions);
    seed_objects_ = mix_seed(seed, kSaltObjects);
    seed_decals_ = mix_seed(seed, kSaltDecals);
    // The version changes with the seed, the map size and the generator
    // version, so a client never reuses a chunk of another world.
    chunk_version_ = mix_seed(seed ^ (static_cast<std::uint64_t>(data_.settings.generator_version) << 32),
                              kSaltVersion + static_cast<std::uint32_t>(data_.settings.map_chunks));
    if (chunk_version_ == 0) chunk_version_ = 1;
}

bool WorldGenerator::chunk_in_map(std::int32_t cx, std::int32_t cy) const {
    return cx >= 0 && cy >= 0 && cx < map_chunks() && cy < map_chunks();
}

bool WorldGenerator::tile_in_map(std::int64_t tx, std::int64_t ty) const {
    return tx >= 0 && ty >= 0 && tx < map_tiles() && ty < map_tiles();
}

// ------------------------------------------------------------ layers ---

WorldGenerator::Layers WorldGenerator::layers_at(float x, float y) const {
    const GeneratorSettings& s = data_.settings;
    const auto size = static_cast<float>(map_tiles());

    // Continent: noise read through a warped domain (irregular coasts) minus
    // an elliptical falloff, flat in the middle and steep near the border.
    const float warp_x = s.warp_strength * (fbm(seed_warp_x_, x * s.warp_scale, y * s.warp_scale, 2) * 2.0f - 1.0f);
    const float warp_y = s.warp_strength * (fbm(seed_warp_y_, x * s.warp_scale, y * s.warp_scale, 2) * 2.0f - 1.0f);
    const float n = fbm(seed_continent_, (x + warp_x) * s.continent_scale, (y + warp_y) * s.continent_scale,
                        s.continent_octaves);
    const float dx = (x / size - 0.5f) * 2.0f / s.falloff_radius_x;
    const float dy = (y / size - 0.5f) * 2.0f / s.falloff_radius_y;
    const float r2 = dx * dx + dy * dy;
    const float elevation = clamp01(n + s.land_bias - r2 * r2 * s.falloff_strength);

    // Temperature: cold in the north (small y) and high up.
    const float latitude = y / size;
    const float temp_noise = stretch(fbm(seed_temperature_, x * s.temperature_scale, y * s.temperature_scale, 2));
    const float temperature = latitude * (1.0f - s.temperature_noise) + temp_noise * s.temperature_noise -
                              std::max(0.0f, elevation - 0.55f) * s.altitude_cooling;

    const float moisture = stretch(fbm(seed_moisture_, x * s.moisture_scale, y * s.moisture_scale, 3));
    return {elevation, temperature, moisture};
}

const Biome& WorldGenerator::biome_for(const Layers& l) const {
    for (const Biome& b : data_.settings.biomes) {
        if (l.elevation >= b.elevation_min && l.elevation < b.elevation_max && l.temperature >= b.temperature_min &&
            l.temperature < b.temperature_max && l.moisture >= b.moisture_min && l.moisture < b.moisture_max) {
            return b;
        }
    }
    return data_.settings.biomes.back();  // the last one is the catch-all
}

CornerSample WorldGenerator::sample_corner(std::int32_t gx, std::int32_t gy) const {
    const Biome& ocean = data_.settings.biomes.front();
    if (gx < 0 || gy < 0 || gx > map_tiles() || gy > map_tiles()) return {ocean.ground, ocean.id};

    const GeneratorSettings& s = data_.settings;
    const auto x = static_cast<float>(gx);
    const auto y = static_cast<float>(gy);
    const Layers layers = layers_at(x, y);
    const Biome& biome = biome_for(layers);

    std::uint8_t terrain = biome.ground;
    if (biome.secondary && fbm(seed_detail_, x * s.detail_scale, y * s.detail_scale, 2) > biome.secondary_threshold) {
        terrain = *biome.secondary;
    }
    // Rivers: a thin band where another noise crosses 0.5, on low land only.
    if (!data_.terrain.water(biome.ground) && layers.elevation >= s.river_elevation_min &&
        layers.elevation < s.river_elevation_max) {
        const float r = fbm(seed_river_, x * s.river_scale, y * s.river_scale, 3);
        if (std::fabs(r - 0.5f) < s.river_width) terrain = s.river_terrain;
    }
    return {terrain, biome.id};
}

bool WorldGenerator::tile_walkable(std::int32_t tx, std::int32_t ty) const {
    if (!tile_in_map(tx, ty)) return false;
    for (int j = 0; j <= 1; ++j) {
        for (int i = 0; i <= 1; ++i) {
            if (!data_.terrain.walkable(sample_corner(tx + i, ty + j).terrain)) return false;
        }
    }
    return true;
}

bool WorldGenerator::tile_swim(std::int32_t tx, std::int32_t ty) const {
    if (!tile_in_map(tx, ty)) return false;
    for (int j = 0; j <= 1; ++j) {
        for (int i = 0; i <= 1; ++i) {
            if (!data_.terrain.swim(sample_corner(tx + i, ty + j).terrain)) return false;
        }
    }
    return true;
}

bool WorldGenerator::tile_is_land(std::int32_t tx, std::int32_t ty) const {
    if (!tile_in_map(tx, ty)) return false;
    for (int j = 0; j <= 1; ++j) {
        for (int i = 0; i <= 1; ++i) {
            const std::uint8_t t = sample_corner(tx + i, ty + j).terrain;
            if (!data_.terrain.walkable(t) || data_.terrain.water(t)) return false;
        }
    }
    return true;
}

// ------------------------------------------------------------ chunks ---

ChunkData WorldGenerator::generate_chunk(std::int32_t cx, std::int32_t cy) const {
    ChunkData chunk;
    chunk.cx = cx;
    chunk.cy = cy;
    chunk.version = chunk_version_;
    chunk.decal_seed = hash32(seed_decals_, cx, cy);
    const std::int32_t gx0 = cx * kChunkTiles;
    const std::int32_t gy0 = cy * kChunkTiles;
    for (int j = 0; j < kChunkCorners; ++j) {
        for (int i = 0; i < kChunkCorners; ++i) {
            const CornerSample sample = sample_corner(gx0 + i, gy0 + j);
            const auto index = static_cast<std::size_t>(j * kChunkCorners + i);
            chunk.corners[index] = sample.terrain;
            chunk.biomes[index] = sample.biome;
        }
    }
    apply_marks(chunk);
    place_objects(chunk);
    return chunk;
}

// Paints the ground of the points of interest (cobbles in capitals...). Only
// on walkable land corners, so whether a tile is walkable never changes and
// tile_walkable() agrees with the generated chunk.
void WorldGenerator::apply_marks(ChunkData& chunk) const {
    const float gx0 = static_cast<float>(chunk.cx * kChunkTiles);
    const float gy0 = static_cast<float>(chunk.cy * kChunkTiles);
    for (const PointOfInterest& poi : pois_) {
        const PoiMark& mark = data_.settings.marks[static_cast<std::size_t>(poi.kind)];
        if (!mark.terrain || mark.radius <= 0) continue;
        const auto r = static_cast<float>(mark.radius);
        if (poi.x + r < gx0 || poi.x - r > gx0 + kChunkTiles || poi.y + r < gy0 || poi.y - r > gy0 + kChunkTiles) continue;
        for (int j = 0; j < kChunkCorners; ++j) {
            for (int i = 0; i < kChunkCorners; ++i) {
                if (distance(gx0 + static_cast<float>(i), gy0 + static_cast<float>(j), poi.x, poi.y) > r) continue;
                auto& corner = chunk.corners[static_cast<std::size_t>(j * kChunkCorners + i)];
                if (data_.terrain.walkable(corner) && !data_.terrain.water(corner)) corner = *mark.terrain;
            }
        }
    }
}

bool WorldGenerator::near_poi(float x, float y, int extra) const {
    for (const PointOfInterest& poi : pois_) {
        const PoiMark& mark = data_.settings.marks[static_cast<std::size_t>(poi.kind)];
        if (distance(x, y, poi.x, poi.y) <= static_cast<float>(mark.radius + extra)) return true;
    }
    return false;
}

// At most one object per 4 x 4 block of tiles: 256 candidates per chunk.
void WorldGenerator::place_objects(ChunkData& chunk) const {
    constexpr int kBlock = 4;
    const std::int32_t gx0 = chunk.cx * kChunkTiles;
    const std::int32_t gy0 = chunk.cy * kChunkTiles;
    for (int by = 0; by < kChunkTiles / kBlock; ++by) {
        for (int bx = 0; bx < kChunkTiles / kBlock; ++bx) {
            if (chunk.objects.size() >= kMaxObjectsPerChunk) return;
            const std::int32_t bgx = gx0 + bx * kBlock;
            const std::int32_t bgy = gy0 + by * kBlock;
            const std::uint8_t biome_id = chunk.biome(bx * kBlock, by * kBlock);
            const Biome* biome = nullptr;
            for (const Biome& b : data_.settings.biomes) {
                if (b.id == biome_id) biome = &b;
            }
            if (!biome || biome->total_weight == 0) continue;
            if (unit(hash32(seed_objects_, bgx, bgy)) >= biome->object_density) continue;

            const std::uint32_t h = hash32(seed_objects_ + 1, bgx, bgy);
            const int li = bx * kBlock + static_cast<int>(h & 3u);
            const int lj = by * kBlock + static_cast<int>((h >> 2) & 3u);
            bool land = true;
            for (int j = 0; j <= 1 && land; ++j) {
                for (int i = 0; i <= 1 && land; ++i) {
                    const std::uint8_t t = chunk.corner(li + i, lj + j);
                    land = data_.terrain.walkable(t) && !data_.terrain.water(t);
                }
            }
            if (!land) continue;
            const float x = static_cast<float>(gx0 + li) + 0.25f + 0.5f * unit(hash32(seed_objects_ + 2, bgx, bgy));
            const float y = static_cast<float>(gy0 + lj) + 0.25f + 0.5f * unit(hash32(seed_objects_ + 3, bgx, bgy));
            if (near_poi(x, y, 2)) continue;

            std::uint32_t pick = (h >> 8) % biome->total_weight;
            for (const ObjectChance& chance : biome->objects) {
                if (pick < chance.weight) {
                    chunk.objects.push_back({chance.kind, x, y});
                    break;
                }
                pick -= chance.weight;
            }
        }
    }
}

// ----------------------------------------------------------- regions ---

int WorldGenerator::region_cells() const {
    const int cell = data_.settings.region_cell_tiles;
    return (map_tiles() + cell - 1) / cell;
}

// Jittered grid: one Voronoi seed per cell, somewhere in its middle 70 %.
void WorldGenerator::region_seed(int i, int j, float& x, float& y) const {
    const auto cell = static_cast<float>(data_.settings.region_cell_tiles);
    x = (static_cast<float>(i) + 0.15f + 0.7f * unit(hash32(seed_regions_, i, j))) * cell;
    y = (static_cast<float>(j) + 0.15f + 0.7f * unit(hash32(seed_regions_ + 1, i, j))) * cell;
}

std::uint32_t WorldGenerator::region_at(float x, float y) const {
    if (x < 0.0f || y < 0.0f || x >= static_cast<float>(map_tiles()) || y >= static_cast<float>(map_tiles())) return 0;
    const int cells = region_cells();
    const auto cell = static_cast<float>(data_.settings.region_cell_tiles);
    const int ci = std::min(cells - 1, static_cast<int>(x / cell));
    const int cj = std::min(cells - 1, static_cast<int>(y / cell));
    // The nearest seed is always in one of the 9 cells around.
    float best = 1e30f;
    std::uint32_t best_id = 0;
    for (int j = std::max(0, cj - 1); j <= std::min(cells - 1, cj + 1); ++j) {
        for (int i = std::max(0, ci - 1); i <= std::min(cells - 1, ci + 1); ++i) {
            float sx = 0.0f, sy = 0.0f;
            region_seed(i, j, sx, sy);
            const float d = (sx - x) * (sx - x) + (sy - y) * (sy - y);
            if (d < best) {
                best = d;
                best_id = static_cast<std::uint32_t>(j * cells + i + 1);
            }
        }
    }
    return best_id;
}

std::optional<Position> WorldGenerator::find_land_near(float x, float y, float max_radius, int step,
                                                       std::uint32_t region_id) const {
    const auto ox = static_cast<std::int32_t>(std::floor(x));
    const auto oy = static_cast<std::int32_t>(std::floor(y));
    const int max_r = static_cast<int>(max_radius);
    auto check = [&](std::int32_t tx, std::int32_t ty) -> std::optional<Position> {
        if (!tile_in_map(tx, ty)) return std::nullopt;
        const float px = static_cast<float>(tx) + 0.5f;
        const float py = static_cast<float>(ty) + 0.5f;
        if (region_id != 0 && region_at(px, py) != region_id) return std::nullopt;
        // Cheap test first: one corner, then the whole tile.
        const std::uint8_t first = sample_corner(tx, ty).terrain;
        if (!data_.terrain.walkable(first) || data_.terrain.water(first)) return std::nullopt;
        if (!tile_is_land(tx, ty)) return std::nullopt;
        return Position{kContinentMapId, px, py, Facing::south};
    };
    for (int r = 0; r <= max_r; r += step) {
        if (r == 0) {
            if (auto p = check(ox, oy)) return p;
            continue;
        }
        // Square ring at distance r, walked in a fixed order (deterministic).
        for (int d = -r; d <= r; d += step) {
            if (auto p = check(ox + d, oy - r)) return p;
            if (auto p = check(ox + d, oy + r)) return p;
            if (d != -r && d != r) {
                if (auto p = check(ox - r, oy + d)) return p;
                if (auto p = check(ox + r, oy + d)) return p;
            }
        }
    }
    return std::nullopt;
}

bool WorldGenerator::build_layout(std::string& error) {
    const GeneratorSettings& s = data_.settings;
    const int cells = region_cells();
    const auto size = static_cast<float>(map_tiles());
    const float seal_x = s.seal_home_x * size, seal_y = s.seal_home_y * size;
    const float veil_x = s.veil_home_x * size, veil_y = s.veil_home_y * size;
    regions_.clear();
    pois_.clear();

    // 0. A coarse land map (one sample every kCoarse tiles), so finding land
    //    in a province does not search the open sea tile by tile.
    constexpr int kCoarse = 16;
    const int coarse_n = map_tiles() / kCoarse;
    std::vector<bool> coarse_land(static_cast<std::size_t>(coarse_n) * coarse_n);
    for (int gj = 0; gj < coarse_n; ++gj) {
        for (int gi = 0; gi < coarse_n; ++gi) {
            const std::uint8_t t = sample_corner(gi * kCoarse + kCoarse / 2, gj * kCoarse + kCoarse / 2).terrain;
            coarse_land[static_cast<std::size_t>(gj * coarse_n + gi)] = data_.terrain.walkable(t) && !data_.terrain.water(t);
        }
    }

    // 1. Regions: centre on the land closest to the Voronoi seed (if the
    //    province has any), faction and level.
    const int cell = s.region_cell_tiles;
    for (int j = 0; j < cells; ++j) {
        for (int i = 0; i < cells; ++i) {
            RegionInfo region;
            region.region_id = static_cast<std::uint32_t>(j * cells + i + 1);
            region.map_id = kContinentMapId;
            region_seed(i, j, region.center_x, region.center_y);
            // A province never reaches farther than one cell from its own.
            const int g0i = std::max(0, (i - 1) * cell / kCoarse), g1i = std::min(coarse_n - 1, (i + 2) * cell / kCoarse);
            const int g0j = std::max(0, (j - 1) * cell / kCoarse), g1j = std::min(coarse_n - 1, (j + 2) * cell / kCoarse);
            float best_d = 1e30f;
            float best_x = 0.0f, best_y = 0.0f;
            for (int gj = g0j; gj <= g1j; ++gj) {
                for (int gi = g0i; gi <= g1i; ++gi) {
                    if (!coarse_land[static_cast<std::size_t>(gj * coarse_n + gi)]) continue;
                    const auto px = static_cast<float>(gi * kCoarse + kCoarse / 2);
                    const auto py = static_cast<float>(gj * kCoarse + kCoarse / 2);
                    const float d = distance(px, py, region.center_x, region.center_y);
                    if (d < best_d && region_at(px, py) == region.region_id) {
                        best_d = d;
                        best_x = px;
                        best_y = py;
                    }
                }
            }
            if (best_d < 1e30f) {
                if (auto land = find_land_near(best_x, best_y, kCoarse, 1, region.region_id)) {
                    region.land = true;
                    region.center_x = land->x;
                    region.center_y = land->y;
                }
            }
            const float to_seal = distance(region.center_x, region.center_y, seal_x, seal_y);
            const float to_veil = distance(region.center_x, region.center_y, veil_x, veil_y);
            if (std::fabs(to_seal - to_veil) < s.contested_band_tiles) {
                region.faction = Faction::none;  // the frontier
            } else {
                region.faction = to_seal < to_veil ? Faction::seal : Faction::veil;
            }
            const float from_home = std::min(to_seal, to_veil);
            region.level = static_cast<std::uint8_t>(
                std::clamp(1 + static_cast<int>(from_home / s.tiles_per_level), 1, s.max_level));
            regions_.push_back(region);
        }
    }

    // 2. Start location and capital of each race: the land regions of its
    //    faction closest to the faction's home, two per race.
    auto add_poi = [&](PoiKind kind, float x, float y, std::uint32_t region_id, Faction faction, std::uint8_t race) {
        PointOfInterest poi;
        poi.poi_id = static_cast<std::uint32_t>(pois_.size() + 1);
        poi.kind = kind;
        poi.map_id = kContinentMapId;
        poi.x = x;
        poi.y = y;
        poi.region_id = region_id;
        poi.faction = faction;
        poi.race_id = race;
        pois_.push_back(poi);
    };
    std::vector<PointOfInterest> capitals;
    for (const Faction faction : {Faction::seal, Faction::veil}) {
        const float hx = faction == Faction::seal ? seal_x : veil_x;
        const float hy = faction == Faction::seal ? seal_y : veil_y;
        std::vector<RegionInfo*> candidates;
        for (auto& region : regions_) {
            if (region.land && region.faction == faction) candidates.push_back(&region);
        }
        std::sort(candidates.begin(), candidates.end(), [&](const RegionInfo* a, const RegionInfo* b) {
            const float da = distance(a->center_x, a->center_y, hx, hy);
            const float db = distance(b->center_x, b->center_y, hx, hy);
            return da != db ? da < db : a->region_id < b->region_id;
        });
        std::vector<RaceStart> races;
        for (const auto& race : data_.races) {
            if (race.faction == faction) races.push_back(race);
        }
        std::sort(races.begin(), races.end(), [](const RaceStart& a, const RaceStart& b) { return a.race_id < b.race_id; });
        if (candidates.size() < races.size() * 2) {
            error = "not enough land regions for the start locations of faction " +
                    std::to_string(static_cast<int>(faction));
            return false;
        }
        for (std::size_t k = 0; k < races.size(); ++k) {
            RegionInfo* start = candidates[2 * k];
            RegionInfo* capital = candidates[2 * k + 1];
            start->level = 1;
            add_poi(PoiKind::start_location, start->center_x, start->center_y, start->region_id, faction,
                    races[k].race_id);
            PointOfInterest c;
            c.kind = PoiKind::capital;
            c.x = capital->center_x;
            c.y = capital->center_y;
            c.region_id = capital->region_id;
            c.faction = faction;
            c.race_id = races[k].race_id;
            capitals.push_back(c);
        }
    }
    for (const auto& c : capitals) add_poi(c.kind, c.x, c.y, c.region_id, c.faction, c.race_id);

    // 3. A graveyard in every land region (off the centre, so it does not
    //    overlap a capital) and a breach in every contested one.
    for (const auto& region : regions_) {
        if (!region.land) continue;
        auto spot = find_land_near(region.center_x + 12.0f, region.center_y + 12.0f, 24.0f, 1, region.region_id);
        const Position graveyard = spot.value_or(Position{kContinentMapId, region.center_x, region.center_y});
        add_poi(PoiKind::graveyard, graveyard.x, graveyard.y, region.region_id, region.faction, 0);
        if (region.faction == Faction::none) {
            add_poi(PoiKind::breach, region.center_x, region.center_y, region.region_id, Faction::none, 0);
        }
    }
    return true;
}

}  // namespace tf::worldgen
