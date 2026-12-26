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

constexpr int kCoarse = 16;  // tiles between two samples of CoarseLand

// FNV-1a: a change in any byte of the layout is a new version of the chunks.
class Hasher {
public:
    void bytes(const void* data, std::size_t size) {
        const auto* p = static_cast<const unsigned char*>(data);
        for (std::size_t i = 0; i < size; ++i) hash_ = (hash_ ^ p[i]) * 1099511628211ull;
    }
    template <typename T>
    void value(T v) { bytes(&v, sizeof v); }
    std::uint64_t result() const { return hash_; }

private:
    std::uint64_t hash_ = 14695981039346656037ull;
};

}  // namespace

WorldGenerator::WorldGenerator(WorldgenData data, Places places) : data_(std::move(data)), places_(std::move(places)) {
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
    base_version_ = mix_seed(seed ^ (static_cast<std::uint64_t>(data_.settings.generator_version) << 32),
                             kSaltVersion + static_cast<std::uint32_t>(data_.settings.map_chunks));
    if (base_version_ == 0) base_version_ = 1;
    chunk_version_ = base_version_;
}

bool WorldGenerator::chunk_in_map(std::int32_t cx, std::int32_t cy) const {
    return cx >= 0 && cy >= 0 && cx < map_chunks() && cy < map_chunks();
}

bool WorldGenerator::tile_in_map(std::int64_t tx, std::int64_t ty) const {
    return tx >= 0 && ty >= 0 && tx < map_tiles() && ty < map_tiles();
}

// ------------------------------------------------------------ layers ---

// The drawn world: the atlas says where there is land and its weather, smoothed
// between the centres of the provinces; the noise makes the coasts and the hills.
WorldGenerator::Layers WorldGenerator::drawn_layers_at(const Atlas& atlas, float x, float y) const {
    const GeneratorSettings& s = data_.settings;
    const auto side = static_cast<float>(s.region_cell_tiles);
    const float wx = x + 0.6f * s.warp_strength * (fbm(seed_warp_x_, x * s.warp_scale, y * s.warp_scale, 2) * 2.0f - 1.0f);
    const float wy = y + 0.6f * s.warp_strength * (fbm(seed_warp_y_, x * s.warp_scale, y * s.warp_scale, 2) * 2.0f - 1.0f);
    const float u = wx / side - 0.5f, v = wy / side - 0.5f;
    const int i = static_cast<int>(std::floor(u)), j = static_cast<int>(std::floor(v));
    const float fu = u - static_cast<float>(i), fv = v - static_cast<float>(j);
    const float su = fu * fu * (3.0f - 2.0f * fu), sv = fv * fv * (3.0f - 2.0f * fv);
    Atlas::Cell mix{0.0f, 0.0f, 0.0f, 0.0f};
    float heaviest = 0.0f;
    std::uint32_t zone_id = 0;
    for (int dj = 0; dj <= 1; ++dj) {
        for (int di = 0; di <= 1; ++di) {
            const float w = (di ? su : 1.0f - su) * (dj ? sv : 1.0f - sv);
            const Atlas::Cell& c = atlas.cell(i + di, j + dj);
            mix.land += w * c.land;
            mix.temperature += w * c.temperature;
            mix.moisture += w * c.moisture;
            mix.height += w * c.height;
            const int zone = atlas.zone_index(i + di, j + dj);
            if (zone >= 0 && w > heaviest) {
                heaviest = w;
                zone_id = atlas.zones[static_cast<std::size_t>(zone)].zone_id;
            }
        }
    }
    if (mix.land <= 0.0f) return {0.0f, 0.5f, 0.5f, 0};  // open sea
    const float ragged = s.coast_noise * (fbm(seed_continent_, x * s.coast_scale, y * s.coast_scale, 4) - 0.5f);
    // 0 at the shore. The heart of a province is always land.
    const float inland = mix.land > 0.97f ? 0.47f : mix.land + ragged * (1.0f - mix.land * mix.land) - 0.5f;
    if (inland <= 0.0f) return {0.45f + inland * 0.6f, mix.temperature, mix.moisture, zone_id};
    const float relief = stretch(fbm(seed_detail_ + 1, x * s.relief_scale, y * s.relief_scale, 4));
    const float ground = 0.49f + relief * (0.12f + 0.30f * mix.height);
    const float rise = clamp01((inland - 0.04f) / 0.2f);
    const float elevation = 0.45f + std::min(inland * 0.5f, 0.026f) + rise * std::max(0.0f, ground - 0.476f);
    const float temperature = mix.temperature - std::max(0.0f, elevation - 0.60f) * s.altitude_cooling +
                              s.zone_temperature_noise * (stretch(fbm(seed_temperature_, x * s.temperature_scale, y * s.temperature_scale, 2)) - 0.5f);
    const float moisture = mix.moisture + s.zone_moisture_noise * (stretch(fbm(seed_moisture_, x * s.moisture_scale, y * s.moisture_scale, 3)) - 0.5f);
    // Two zones whose levels do not meet have a deep river between them.
    const float bank = frontier_distance(x, y);
    if (bank < kRiverReach) {
        const float half = 12.0f + 5.0f * fbm(seed_river_, x * 0.03f, y * 0.03f, 2);
        if (bank < half) return {0.2f, temperature, moisture, zone_id};
        if (bank < half + 4.0f) return {0.43f, temperature, moisture, zone_id};
        if (bank < half + 7.0f) return {std::min(elevation, 0.46f), temperature, moisture, zone_id};
    }
    return {elevation, temperature, moisture, zone_id};
}

// The cells with a neighbour of another zone that begins more than kLevelGap levels
// after this one ends, or the other way round.
void WorldGenerator::find_frontiers() {
    frontiers_.clear();
    const Atlas* atlas = data_.drawn();
    if (!atlas) return;
    const int cells = region_cells();
    frontiers_.assign(static_cast<std::size_t>(cells) * static_cast<std::size_t>(cells), false);
    for (int j = 0; j < cells; ++j) {
        for (int i = 0; i < cells; ++i) {
            for (int dj = -2; dj <= 2; ++dj) {
                for (int di = -2; di <= 2; ++di) {
                    if (far_apart(*atlas, i, j, i + di, j + dj)) frontiers_[static_cast<std::size_t>(j * cells + i)] = true;
                }
            }
        }
    }
}

bool WorldGenerator::far_apart(const Atlas& atlas, int ai, int aj, int bi, int bj) const {
    const int a = atlas.zone_index(ai, aj), b = atlas.zone_index(bi, bj);
    if (a < 0 || b < 0 || a == b) return false;
    const AtlasZone& p = atlas.zones[static_cast<std::size_t>(a)];
    const AtlasZone& q = atlas.zones[static_cast<std::size_t>(b)];
    return std::max<int>(p.min_level, q.min_level) - std::min<int>(p.max_level, q.max_level) > kLevelGap;
}

// Tiles to the border between the province of (x, y) and the next one, if their
// zones are far apart in level; else, a lot.
float WorldGenerator::frontier_distance(float x, float y) const {
    constexpr float kNone = 1e30f;
    if (frontiers_.empty()) return kNone;
    const int cells = region_cells();
    const auto cell = static_cast<float>(data_.settings.region_cell_tiles);
    const int ci = std::clamp(static_cast<int>(x / cell), 0, cells - 1), cj = std::clamp(static_cast<int>(y / cell), 0, cells - 1);
    const Atlas& atlas = *data_.drawn();
    struct Seed {
        float d2, x, y;
        int i, j;
    };
    bool possible = false;
    for (int j = std::max(0, cj - 1); j <= std::min(cells - 1, cj + 1); ++j) {
        for (int i = std::max(0, ci - 1); i <= std::min(cells - 1, ci + 1); ++i) {
            possible = possible || frontiers_[static_cast<std::size_t>(j * cells + i)];
        }
    }
    if (!possible) return kNone;
    std::array<Seed, 9> seeds;
    std::size_t count = 0, own = 0;
    for (int j = std::max(0, cj - 1); j <= std::min(cells - 1, cj + 1); ++j) {
        for (int i = std::max(0, ci - 1); i <= std::min(cells - 1, ci + 1); ++i) {
            if (atlas.zone_index(i, j) < 0) continue;
            Seed& seed = seeds[count];
            seed.i = i;
            seed.j = j;
            region_seed(i, j, seed.x, seed.y);
            seed.d2 = (seed.x - x) * (seed.x - x) + (seed.y - y) * (seed.y - y);
            if (seed.d2 < seeds[own].d2) own = count;
            ++count;
        }
    }
    // The border with another province is the line half way between their seeds.
    float closest = kNone;
    for (std::size_t k = 0; k < count; ++k) {
        if (k == own || !far_apart(atlas, seeds[own].i, seeds[own].j, seeds[k].i, seeds[k].j)) continue;
        closest = std::min(closest, (seeds[k].d2 - seeds[own].d2) / (2.0f * distance(seeds[own].x, seeds[own].y, seeds[k].x, seeds[k].y)));
    }
    return closest;
}

WorldGenerator::Layers WorldGenerator::layers_at(float x, float y) const {
    if (const Atlas* atlas = data_.drawn()) return drawn_layers_at(*atlas, x, y);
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
            l.temperature < b.temperature_max && l.moisture >= b.moisture_min && l.moisture < b.moisture_max &&
            (b.zones.empty() || std::find(b.zones.begin(), b.zones.end(), l.zone_id) != b.zones.end())) {
            return b;
        }
    }
    return data_.settings.biomes.back();  // the last one is the catch-all
}

CornerSample WorldGenerator::sample_corner(std::int32_t gx, std::int32_t gy) const {
    CornerSample sample = natural_corner(gx, gy);
    if (const auto stamped = stamped_terrain(gx, gy); stamped != Blueprint::kKeep) sample.terrain = stamped;
    return sample;
}

CornerSample WorldGenerator::natural_corner(std::int32_t gx, std::int32_t gy) const {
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
    if (!road_pieces_.empty() && road_distance(x, y) <= s.road_half_width) {
        terrain = data_.terrain.water(terrain) ? s.bridge_terrain : s.road_terrain;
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
    for (std::size_t index = 0; index < pois_.size(); ++index) {
        const PointOfInterest& poi = pois_[index];
        const PoiMark& mark = data_.settings.marks[static_cast<std::size_t>(poi.kind)];
        if (!mark.terrain || mark.radius <= 0 || stamp_of_poi_[index] >= 0) continue;  // a plan has its own ground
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

// The same corner that generate_chunk() paints, alone.
CornerSample WorldGenerator::ground_corner(std::int32_t gx, std::int32_t gy) const {
    CornerSample sample = sample_corner(gx, gy);
    if (!data_.terrain.walkable(sample.terrain) || data_.terrain.water(sample.terrain)) return sample;
    for (std::size_t index = 0; index < pois_.size(); ++index) {
        const PoiMark& mark = data_.settings.marks[static_cast<std::size_t>(pois_[index].kind)];
        if (!mark.terrain || mark.radius <= 0 || stamp_of_poi_[index] >= 0) continue;
        if (distance(static_cast<float>(gx), static_cast<float>(gy), pois_[index].x, pois_[index].y) > static_cast<float>(mark.radius)) continue;
        sample.terrain = *mark.terrain;
    }
    return sample;
}

// First the objects of the plans; then nature, at most one object per 4 x 4
// block of tiles (256 candidates per chunk) and never inside a plan.
void WorldGenerator::place_objects(ChunkData& chunk) const {
    constexpr int kBlock = 4;
    const std::int32_t gx0 = chunk.cx * kChunkTiles;
    const std::int32_t gy0 = chunk.cy * kChunkTiles;
    const auto& stamps = stamps_near(gx0, gy0);
    for (const auto index : stamps) {
        const Stamp& stamp = stamps_[index];
        for (const auto& object : stamp.plan->objects) {
            const float x = static_cast<float>(stamp.x0) + object.x;
            const float y = static_cast<float>(stamp.y0) + object.y;
            if (x < static_cast<float>(gx0) || y < static_cast<float>(gy0) || x >= static_cast<float>(gx0 + kChunkTiles) ||
                y >= static_cast<float>(gy0 + kChunkTiles)) continue;
            chunk.objects.push_back({object.kind, x, y});  // check_object_count(): they always fit
        }
    }
    // The clear circles around the points of interest that reach this chunk.
    struct Circle { float x, y, r; };
    std::vector<Circle> clearings;
    for (const PointOfInterest& poi : pois_) {
        const float r = static_cast<float>(data_.settings.marks[static_cast<std::size_t>(poi.kind)].radius + 2);
        if (poi.x + r < static_cast<float>(gx0) || poi.x - r > static_cast<float>(gx0 + kChunkTiles) ||
            poi.y + r < static_cast<float>(gy0) || poi.y - r > static_cast<float>(gy0 + kChunkTiles)) continue;
        clearings.push_back({poi.x, poi.y, r});
    }
    auto reserved = [&](float x, float y) {
        for (const auto index : stamps) {
            if (stamps_[index].covers(x, y, 1.0f)) return true;
        }
        for (const auto& c : clearings) {
            if (distance(x, y, c.x, c.y) <= c.r) return true;
        }
        if (!road_pieces_.empty() && road_distance(x, y) <= data_.settings.road_half_width + 1.0f) return true;
        return false;
    };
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
            if (reserved(x, y)) continue;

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
    // The nearest seed is always in one of the 9 cells around. In the drawn world a
    // beach belongs to the land behind it, never to a province of the sea.
    const Atlas* atlas = data_.drawn();
    float best = 1e30f, best_land = 1e30f;
    std::uint32_t best_id = 0, land_id = 0;
    for (int j = std::max(0, cj - 1); j <= std::min(cells - 1, cj + 1); ++j) {
        for (int i = std::max(0, ci - 1); i <= std::min(cells - 1, ci + 1); ++i) {
            float sx = 0.0f, sy = 0.0f;
            region_seed(i, j, sx, sy);
            const float d = (sx - x) * (sx - x) + (sy - y) * (sy - y);
            if (d < best) {
                best = d;
                best_id = static_cast<std::uint32_t>(j * cells + i + 1);
            }
            if (atlas && d < best_land && atlas->zone_index(i, j) >= 0) {
                best_land = d;
                land_id = static_cast<std::uint32_t>(j * cells + i + 1);
            }
        }
    }
    return land_id != 0 ? land_id : best_id;
}

// ------------------------------------------------------------- roads ---

// Every piece of a road, in the chunks it may reach.
void WorldGenerator::index_roads() {
    road_pieces_.clear();
    if (places_.map_chunks != map_chunks() || places_.seed != seed()) return;
    const float reach = data_.settings.road_half_width + 1.5f;
    for (const Road& road : places_.roads) {
        for (std::size_t i = 1; i < road.points.size(); ++i) {
            const auto [ax, ay] = road.points[i - 1];
            const auto [bx, by] = road.points[i];
            const auto chunk_of = [](float v) { return static_cast<int>(std::floor(v / kChunkTiles)); };
            for (int cy = chunk_of(std::min(ay, by) - reach); cy <= chunk_of(std::max(ay, by) + reach); ++cy) {
                for (int cx = chunk_of(std::min(ax, bx) - reach); cx <= chunk_of(std::max(ax, bx) + reach); ++cx) {
                    if (chunk_in_map(cx, cy)) road_pieces_[std::int64_t{cy} * map_chunks() + cx].push_back({ax, ay, bx, by});
                }
            }
        }
    }
}

float WorldGenerator::road_distance(float x, float y) const {
    const auto cx = static_cast<std::int64_t>(x) / kChunkTiles, cy = static_cast<std::int64_t>(y) / kChunkTiles;
    const auto it = road_pieces_.find(cy * map_chunks() + cx);
    float best = 1e30f;
    if (it == road_pieces_.end()) return best;
    for (const RoadPiece& p : it->second) {
        const float dx = p.bx - p.ax, dy = p.by - p.ay;
        const float length2 = dx * dx + dy * dy;
        const float t = length2 > 0.0f ? clamp01(((x - p.ax) * dx + (y - p.ay) * dy) / length2) : 0.0f;
        best = std::min(best, distance(x, y, p.ax + t * dx, p.ay + t * dy));
    }
    return best;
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

// No land drawn in the 9 cells around: most of the world, and nothing to sample there.
static bool open_sea(const Atlas& atlas, int ci, int cj) {
    for (int j = cj - 1; j <= cj + 1; ++j) {
        for (int i = ci - 1; i <= ci + 1; ++i) {
            if (atlas.zone_index(i, j) >= 0) return false;
        }
    }
    return true;
}

bool WorldGenerator::build_layout(std::string& error) {
    const GeneratorSettings& s = data_.settings;
    const int cells = region_cells();
    const auto size = static_cast<float>(map_tiles());
    const float seal_x = s.seal_home_x * size, seal_y = s.seal_home_y * size;
    const float veil_x = s.veil_home_x * size, veil_y = s.veil_home_y * size;
    find_frontiers();
    regions_.clear();
    pois_.clear();
    stamps_.clear();
    stamps_by_chunk_.assign(static_cast<std::size_t>(map_chunks()) * static_cast<std::size_t>(map_chunks()), {});
    index_roads();
    const Atlas* atlas = data_.drawn();

    // 0. A coarse land map (one sample every kCoarse tiles), so finding land
    //    in a province does not search the open sea tile by tile.
    const int coarse_n = map_tiles() / kCoarse;
    CoarseLand coarse{coarse_n, std::vector<bool>(static_cast<std::size_t>(coarse_n) * coarse_n)};
    for (int gj = 0; gj < coarse_n; ++gj) {
        for (int gi = 0; gi < coarse_n; ++gi) {
            if (atlas && open_sea(*atlas, gi * kCoarse / s.region_cell_tiles, gj * kCoarse / s.region_cell_tiles)) continue;
            const std::uint8_t t = sample_corner(gi * kCoarse + kCoarse / 2, gj * kCoarse + kCoarse / 2).terrain;
            coarse.land[static_cast<std::size_t>(gj * coarse_n + gi)] = data_.terrain.walkable(t) && !data_.terrain.water(t);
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
            const int zone = atlas ? atlas->zone_index(i, j) : -1;
            if (atlas && zone < 0) {  // drawn as sea
                regions_.push_back(region);
                continue;
            }
            // A province never reaches farther than one cell from its own.
            const int g0i = std::max(0, (i - 1) * cell / kCoarse), g1i = std::min(coarse_n - 1, (i + 2) * cell / kCoarse);
            const int g0j = std::max(0, (j - 1) * cell / kCoarse), g1j = std::min(coarse_n - 1, (j + 2) * cell / kCoarse);
            float best_d = 1e30f;
            float best_x = 0.0f, best_y = 0.0f;
            for (int gj = g0j; gj <= g1j; ++gj) {
                for (int gi = g0i; gi <= g1i; ++gi) {
                    if (!coarse.at(gi, gj)) continue;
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
            if (atlas) {
                const AtlasZone& of = atlas->zones[static_cast<std::size_t>(zone)];
                region.zone_id = of.zone_id;
                region.continent_id = of.continent_id;
                region.faction = of.faction;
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
        poi.continent_id = regions_[region_id - 1].continent_id;
        pois_.push_back(poi);
    };
    level_drawn_zones();
    std::vector<PointOfInterest> capitals;
    // The drawn world says where: the way in of the starting zone, and of the capital.
    for (const auto& race : data_.races) {
        if (!atlas) break;
        const RegionInfo *start = nullptr, *capital = nullptr;
        for (const AtlasZone& zone : atlas->zones) {
            if (zone.race_id != race.race_id) continue;
            const RegionInfo& region = regions_[region_id_of(zone.way_in_x, zone.way_in_y) - 1];
            if (region.land && region.zone_id == zone.zone_id) (zone.starter ? start : capital) = &region;
        }
        if (!start || !capital) {
            error = "the atlas has no start location or capital for race " + std::to_string(static_cast<int>(race.race_id));
            return false;
        }
        add_poi(PoiKind::start_location, start->center_x, start->center_y, start->region_id, race.faction, race.race_id);
        PointOfInterest c;
        c.kind = PoiKind::capital;
        c.x = capital->center_x;
        c.y = capital->center_y;
        c.region_id = capital->region_id;
        c.faction = race.faction;
        c.race_id = race.race_id;
        capitals.push_back(c);
    }
    for (const Faction faction : {Faction::seal, Faction::veil}) {
        if (atlas) break;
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
        if (region.faction == Faction::none && (!atlas || has_breach(region))) {
            add_poi(PoiKind::breach, region.center_x, region.center_y, region.region_id, Faction::none, 0);
        }
    }

    // 4. The designed places. Their points go after the generated ones, whose
    //    poi_id is saved in the characters (known post houses).
    if (!place_structures(coarse, error)) return false;
    move_graveyards_out_of_places();
    level_zones();
    chunk_version_ = hash_layout();
    return check_object_count(error);
}

// ------------------------------------------------------------ places ---

const std::vector<std::uint32_t>& WorldGenerator::stamps_near(std::int32_t gx, std::int32_t gy) const {
    static const std::vector<std::uint32_t> none;
    if (stamps_.empty() || gx < 0 || gy < 0) return none;
    // The last row and column of corners belong to the last chunk.
    const int cx = std::min(gx / kChunkTiles, map_chunks() - 1);
    const int cy = std::min(gy / kChunkTiles, map_chunks() - 1);
    return stamps_by_chunk_[static_cast<std::size_t>(cy) * static_cast<std::size_t>(map_chunks()) + static_cast<std::size_t>(cx)];
}

std::uint8_t WorldGenerator::stamped_terrain(std::int32_t gx, std::int32_t gy) const {
    for (const auto index : stamps_near(gx, gy)) {
        const Stamp& stamp = stamps_[index];
        if (const auto terrain = stamp.plan->corner(gx - stamp.x0, gy - stamp.y0); terrain != Blueprint::kKeep) return terrain;
    }
    return Blueprint::kKeep;
}

bool WorldGenerator::add_stamp(std::size_t poi, const PlaceDef& def, std::int32_t x, std::int32_t y, std::string& error) {
    Stamp stamp{def.plan, x - def.plan->origin_x, y - def.plan->origin_y, poi};
    const int right = stamp.x0 + def.plan->width - 1, bottom = stamp.y0 + def.plan->height - 1;
    if (stamp.x0 < 0 || stamp.y0 < 0 || right >= map_tiles() || bottom >= map_tiles()) {
        error = def.key + " does not fit in the map";
        return false;
    }
    for (const Stamp& other : stamps_) {
        if (stamp.x0 <= other.x0 + other.plan->width && other.x0 <= right + 1 &&
            stamp.y0 <= other.y0 + other.plan->height && other.y0 <= bottom + 1) {
            error = def.key + " overlaps " + pois_[other.poi].key;
            return false;
        }
    }
    const int margin = static_cast<int>(kPlaceMargin);
    const auto index = static_cast<std::uint32_t>(stamps_.size());
    for (int cy = std::max(0, stamp.y0 - margin) / kChunkTiles; cy <= std::min(map_chunks() - 1, (bottom + margin) / kChunkTiles); ++cy) {
        for (int cx = std::max(0, stamp.x0 - margin) / kChunkTiles; cx <= std::min(map_chunks() - 1, (right + margin) / kChunkTiles); ++cx) {
            stamps_by_chunk_[static_cast<std::size_t>(cy) * static_cast<std::size_t>(map_chunks()) + static_cast<std::size_t>(cx)].push_back(index);
        }
    }
    pois_[poi].x = static_cast<float>(x) + 0.5f;
    pois_[poi].y = static_cast<float>(y) + 0.5f;
    stamps_.push_back(std::move(stamp));
    return true;
}

// Worlds without designed coordinates: the driest place of the region for the
// whole plan, away from the start locations and the other cities.
std::pair<std::int32_t, std::int32_t> WorldGenerator::capital_site(const RegionInfo& region, const Blueprint& plan,
                                                                   const CoarseLand& coarse) const {
    const auto centre_x = static_cast<std::int32_t>(region.center_x), centre_y = static_cast<std::int32_t>(region.center_y);
    std::pair best{std::clamp(centre_x, plan.width, map_tiles() - plan.width),
                   std::clamp(centre_y, plan.height, map_tiles() - plan.height)};
    float best_score = 1e30f;
    const int half_w = plan.width / 2 / kCoarse + 1, half_h = plan.height / 2 / kCoarse + 1;
    const int reach = data_.settings.region_cell_tiles / kCoarse;
    for (int gj = centre_y / kCoarse - reach; gj <= centre_y / kCoarse + reach; ++gj) {
        for (int gi = centre_x / kCoarse - reach; gi <= centre_x / kCoarse + reach; ++gi) {
            if (!coarse.at(gi, gj)) continue;
            const std::int32_t x = gi * kCoarse + kCoarse / 2, y = gj * kCoarse + kCoarse / 2;
            const auto fx = static_cast<float>(x), fy = static_cast<float>(y);
            if (x < plan.width || y < plan.height || x > map_tiles() - plan.width || y > map_tiles() - plan.height ||
                region_at(fx, fy) != region.region_id) continue;
            float score = distance(fx, fy, region.center_x, region.center_y) / 64.0f;
            for (int j = -half_h; j <= half_h; ++j) {
                for (int i = -half_w; i <= half_w; ++i) score += coarse.at(gi + i, gj + j) ? 0.0f : 4.0f;
            }
            const auto w = static_cast<float>(plan.width), h = static_cast<float>(plan.height);
            for (const Stamp& other : stamps_) {
                const auto& poi = pois_[other.poi];
                if (std::fabs(poi.x - fx) < (w + static_cast<float>(other.plan->width)) / 2.0f + kCoarse &&
                    std::fabs(poi.y - fy) < (h + static_cast<float>(other.plan->height)) / 2.0f + kCoarse) score += 10000.0f;
            }
            for (const auto& poi : pois_) {
                if (poi.kind == PoiKind::start_location && std::fabs(poi.x - fx) < w / 2.0f + kCoarse &&
                    std::fabs(poi.y - fy) < h / 2.0f + kCoarse) score += 1000.0f;
            }
            if (score < best_score) {
                best_score = score;
                best = {x, y};
            }
        }
    }
    return best;
}

bool WorldGenerator::place_structures(const CoarseLand& coarse, std::string& error) {
    const bool designed = places_.map_chunks == map_chunks() && places_.seed == seed();
    stamp_of_poi_.assign(pois_.size(), -1);
    places_by_key_.clear();
    auto build = [&](std::size_t index, const PlaceDef& def) {
        pois_[index].key = def.key;
        pois_[index].name = def.name;
        places_by_key_[def.key] = index;
        // The land around a start is only known in the designed world.
        if (!def.plan || (def.kind == PoiKind::start_location && !designed)) return true;
        const auto site = designed ? std::pair{def.x, def.y}
                                   : capital_site(regions_[pois_[index].region_id - 1], *def.plan, coarse);
        stamp_of_poi_[index] = static_cast<std::int32_t>(stamps_.size());
        return add_stamp(index, def, site.first, site.second, error);
    };
    for (const PlaceDef& def : places_.places) {
        if (def.kind == PoiKind::start_location || def.kind == PoiKind::capital) {
            const auto it = std::find_if(pois_.begin(), pois_.end(), [&](const PointOfInterest& poi) {
                return poi.kind == def.kind && poi.race_id == def.race_id;
            });
            if (it != pois_.end() && !build(static_cast<std::size_t>(it - pois_.begin()), def)) return false;
        } else if (designed) {
            PointOfInterest poi;
            poi.poi_id = static_cast<std::uint32_t>(pois_.size() + 1);
            poi.kind = def.kind;
            poi.map_id = kContinentMapId;
            poi.region_id = def.region_id != 0
                                ? def.region_id
                                : region_at(static_cast<float>(def.x) + 0.5f, static_cast<float>(def.y) + 0.5f);
            poi.faction = def.faction;
            poi.continent_id = regions_[poi.region_id - 1].continent_id;
            pois_.push_back(poi);
            stamp_of_poi_.push_back(-1);
            if (!build(pois_.size() - 1, def)) return false;
        }
    }
    return true;
}

// The graveyard of the region of a capital or a start is the one of its plan; any other that a
// plan has covered goes to the nearest land outside.
void WorldGenerator::move_graveyards_out_of_places() {
    for (auto& graveyard : pois_) {
        if (graveyard.kind != PoiKind::graveyard) continue;
        bool in_city = false;
        for (const auto& poi : pois_) {
            if ((poi.kind != PoiKind::capital && poi.kind != PoiKind::start_location) || poi.region_id != graveyard.region_id) continue;
            if (const auto at = mark(poi.key, "graveyard")) {
                graveyard.x = at->x;
                graveyard.y = at->y;
                in_city = true;
            }
        }
        if (in_city || !place_at(graveyard.x, graveyard.y, 2.0f)) continue;
        const float x = graveyard.x, y = graveyard.y;
        bool found = false;
        for (int r = 4; r <= 160 && !found; r += 4) {
            for (int d = -r; d <= r && !found; d += 4) {
                for (const auto& [dx, dy] : {std::pair{d, -r}, std::pair{d, r}, std::pair{-r, d}, std::pair{r, d}}) {
                    const float px = x + static_cast<float>(dx), py = y + static_cast<float>(dy);
                    if (place_at(px, py, 2.0f) || !tile_is_land(static_cast<std::int32_t>(px), static_cast<std::int32_t>(py))) continue;
                    graveyard.x = px;
                    graveyard.y = py;
                    found = true;
                    break;
                }
            }
        }
    }
}

// The zone decides the levels: its regions share its range, the closest to home
// first. The creatures of a region go up to its level + 3 (08, R4).
void WorldGenerator::level_zones() {
    if (data_.drawn()) return;  // level_drawn_zones
    if (places_.map_chunks != map_chunks() || places_.seed != seed()) return;
    const GeneratorSettings& s = data_.settings;
    const auto size = static_cast<float>(map_tiles());
    auto from_home = [&](const RegionInfo& r) {
        return std::min(distance(r.center_x, r.center_y, s.seal_home_x * size, s.seal_home_y * size),
                        distance(r.center_x, r.center_y, s.veil_home_x * size, s.veil_home_y * size));
    };
    for (const ZoneRegions& zone : places_.zones) {
        std::vector<RegionInfo*> members;
        for (const auto id : zone.regions) {
            if (id >= 1 && id <= regions_.size()) members.push_back(&regions_[id - 1]);
        }
        for (const auto& poi : pois_) {
            if (zone.race_id != 0 && poi.kind == zone.home && poi.race_id == zone.race_id) members.push_back(&regions_[poi.region_id - 1]);
        }
        std::sort(members.begin(), members.end(),
                  [&](const RegionInfo* a, const RegionInfo* b) { return from_home(*a) < from_home(*b); });
        const int spread = std::max(0, zone.max_level - zone.min_level - 3);
        for (std::size_t i = 0; i < members.size(); ++i) {
            const int up = members.size() < 2 ? 0 : spread * static_cast<int>(i) / static_cast<int>(members.size() - 1);
            members[i]->zone_id = zone.zone_id;
            members[i]->level = static_cast<std::uint8_t>(zone.min_level + up);
        }
    }
}

// The drawn world: the farther from the way in of its zone, the higher the level
// (the same sum as in tools/world/atlas.py, spread).
void WorldGenerator::level_drawn_zones() {
    const Atlas* atlas = data_.drawn();
    if (!atlas) return;
    const int cells = region_cells();
    for (const AtlasZone& zone : atlas->zones) {
        const auto far = [&](const RegionInfo& r) {
            const int cell = static_cast<int>(r.region_id) - 1;
            return std::hypot(static_cast<float>(cell % cells - zone.way_in_x), static_cast<float>(cell / cells - zone.way_in_y));
        };
        float near = 1e30f, top = 0.0f;
        for (const auto& r : regions_) {
            if (r.zone_id != zone.zone_id) continue;
            near = std::min(near, far(r));
            top = std::max(top, far(r));
        }
        const auto spread = static_cast<float>(std::max(0, zone.max_level - zone.min_level - 3));
        for (auto& r : regions_) {
            if (r.zone_id == zone.zone_id) r.level = static_cast<std::uint8_t>(zone.min_level + std::lround((far(r) - near) / std::max(top - near, 1e-6f) * spread));
        }
    }
}

// A few provinces of each disputed zone, one after another on the way through it.
bool WorldGenerator::has_breach(const RegionInfo& region) const {
    std::vector<std::pair<int, std::uint32_t>> own;
    for (const auto& r : regions_) {
        if (r.land && r.zone_id == region.zone_id) own.emplace_back(r.level, r.region_id);
    }
    std::sort(own.begin(), own.end());
    const auto many = static_cast<std::size_t>(data_.settings.breaches_per_zone);
    for (std::size_t k = 1; k <= many; ++k) {
        if (own[k * own.size() / (many + 1)].second == region.region_id) return true;
    }
    return false;
}

bool WorldGenerator::check_object_count(std::string& error) const {
    std::unordered_map<std::int64_t, std::size_t> count;
    for (const Stamp& stamp : stamps_) {
        for (const auto& object : stamp.plan->objects) {
            const auto cx = static_cast<std::int64_t>(static_cast<float>(stamp.x0) + object.x) / kChunkTiles;
            const auto cy = static_cast<std::int64_t>(static_cast<float>(stamp.y0) + object.y) / kChunkTiles;
            if (++count[cy * map_chunks() + cx] > kMaxObjectsPerChunk) {
                error = pois_[stamp.poi].key + ": more than 255 objects in a chunk";
                return false;
            }
        }
    }
    return true;
}

std::uint32_t WorldGenerator::hash_layout() const {
    Hasher hasher;
    hasher.value(base_version_);
    for (const auto& poi : pois_) {
        hasher.value(poi.kind);
        hasher.value(poi.x);
        hasher.value(poi.y);
    }
    for (const Stamp& stamp : stamps_) {
        hasher.value(stamp.x0);
        hasher.value(stamp.y0);
        hasher.value(stamp.plan->width);
        hasher.bytes(stamp.plan->corners.data(), stamp.plan->corners.size());
        for (const auto& object : stamp.plan->objects) {
            hasher.value(object.kind);
            hasher.value(object.x);
            hasher.value(object.y);
        }
    }
    const auto h = hasher.result();
    const auto folded = static_cast<std::uint32_t>(h ^ (h >> 32));
    return folded == 0 ? 1 : folded;
}

const PointOfInterest* WorldGenerator::place(std::string_view key) const {
    const auto it = places_by_key_.find(std::string(key));
    return it == places_by_key_.end() ? nullptr : &pois_[it->second];
}

const PointOfInterest* WorldGenerator::place_at(float x, float y, float margin) const {
    if (!std::isfinite(x) || !std::isfinite(y) || x < 0.0f || y < 0.0f) return nullptr;
    if (x >= static_cast<float>(map_tiles()) || y >= static_cast<float>(map_tiles())) return nullptr;
    for (const auto index : stamps_near(static_cast<std::int32_t>(x), static_cast<std::int32_t>(y))) {
        if (stamps_[index].covers(x, y, std::min(margin, kPlaceMargin))) return &pois_[stamps_[index].poi];
    }
    return nullptr;
}

std::optional<Position> WorldGenerator::mark(std::string_view place_key, std::string_view name) const {
    const auto it = places_by_key_.find(std::string(place_key));
    if (it == places_by_key_.end() || stamp_of_poi_[it->second] < 0) return std::nullopt;
    const Stamp& stamp = stamps_[static_cast<std::size_t>(stamp_of_poi_[it->second])];
    const auto at = stamp.plan->marks.find(std::string(name));
    if (at == stamp.plan->marks.end()) return std::nullopt;
    return Position{kContinentMapId, static_cast<float>(stamp.x0) + at->second.first,
                    static_cast<float>(stamp.y0) + at->second.second, Facing::south};
}

std::vector<std::string> WorldGenerator::marks_of(std::string_view place_key) const {
    std::vector<std::string> out;
    const auto it = places_by_key_.find(std::string(place_key));
    if (it == places_by_key_.end() || stamp_of_poi_[it->second] < 0) return out;
    for (const auto& [name, at] : stamps_[static_cast<std::size_t>(stamp_of_poi_[it->second])].plan->marks) out.push_back(name);
    return out;
}

}  // namespace tf::worldgen
