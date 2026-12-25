#include "game/systems/s22_worldgen/world_terrain.hpp"

#include "common/metrics.hpp"

#include <chrono>
#include <cmath>
#include <limits>

namespace tf::worldgen {

std::int32_t chunk_of(float coordinate) {
    return static_cast<std::int32_t>(std::floor(coordinate / static_cast<float>(kChunkTiles)));
}

// --------------------------------------------------------- ChunkCache ---

std::shared_ptr<const ChunkData> ChunkCache::get(std::int32_t cx, std::int32_t cy, std::uint64_t now_ms) {
    Entry& entry = chunks_[key(cx, cy)];
    if (!entry.data) {
        const auto start = std::chrono::steady_clock::now();
        entry.data = std::make_shared<const ChunkData>(generator_.generate_chunk(cx, cy));
        const auto us = std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now() - start);
        metrics().increment("worldgen.chunks_generated");
        metrics().increment("worldgen.chunk_generate_us", static_cast<std::uint64_t>(us.count()));
    }
    entry.last_needed_ms = now_ms;
    return entry.data;
}

std::shared_ptr<const ChunkData> ChunkCache::find(std::int32_t cx, std::int32_t cy) const {
    auto it = chunks_.find(key(cx, cy));
    return it == chunks_.end() ? nullptr : it->second.data;
}

void ChunkCache::touch(std::int32_t cx, std::int32_t cy, std::uint64_t now_ms) {
    auto it = chunks_.find(key(cx, cy));
    if (it != chunks_.end()) it->second.last_needed_ms = now_ms;
}

std::size_t ChunkCache::sweep(std::uint64_t now_ms, std::uint64_t delay_ms) {
    std::size_t removed = 0;
    for (auto it = chunks_.begin(); it != chunks_.end();) {
        if (now_ms >= it->second.last_needed_ms + delay_ms) {
            it = chunks_.erase(it);
            ++removed;
        } else {
            ++it;
        }
    }
    if (removed > 0) metrics().increment("worldgen.chunks_unloaded", removed);
    return removed;
}

// ------------------------------------------------------- WorldTerrain ---

WorldTerrain::WorldTerrain(std::unique_ptr<WorldGenerator> generator, std::function<std::uint64_t()> clock)
    : generator_(std::move(generator)), clock_(std::move(clock)), cache_(*generator_) {}

std::shared_ptr<const ChunkData> WorldTerrain::chunk(std::int32_t cx, std::int32_t cy) const {
    if (!generator_->chunk_in_map(cx, cy)) return nullptr;
    return cache_.get(cx, cy, clock_ ? clock_() : 0);
}

namespace {

// Tile and local corner of a position inside its chunk.
struct TileRef {
    std::int32_t tx, ty, cx, cy;
    int li, lj;
};

std::optional<TileRef> tile_ref(const WorldGenerator& generator, float x, float y) {
    if (!std::isfinite(x) || !std::isfinite(y)) return std::nullopt;
    const double fx = std::floor(static_cast<double>(x));
    const double fy = std::floor(static_cast<double>(y));
    if (fx < 0.0 || fy < 0.0 || fx >= generator.map_tiles() || fy >= generator.map_tiles()) return std::nullopt;
    TileRef ref{};
    ref.tx = static_cast<std::int32_t>(fx);
    ref.ty = static_cast<std::int32_t>(fy);
    ref.cx = ref.tx / kChunkTiles;
    ref.cy = ref.ty / kChunkTiles;
    ref.li = ref.tx - ref.cx * kChunkTiles;
    ref.lj = ref.ty - ref.cy * kChunkTiles;
    return ref;
}

}  // namespace

TerrainInfo WorldTerrain::at(std::uint32_t map_id, float x, float y) const {
    TerrainInfo info;
    auto ref = map_id == kContinentMapId ? tile_ref(*generator_, x, y) : std::nullopt;
    if (!ref) {
        info.walkable = false;
        info.water = true;
        return info;
    }
    auto data = chunk(ref->cx, ref->cy);
    const TerrainCatalog& catalog = generator_->terrain();
    info.tile = data->corner(ref->li, ref->lj);
    info.biome = data->biome(ref->li, ref->lj);
    info.water = catalog.water(info.tile);
    info.walkable = true;
    for (int j = 0; j <= 1; ++j) {
        for (int i = 0; i <= 1; ++i) {
            if (!catalog.walkable(data->corner(ref->li + i, ref->lj + j))) info.walkable = false;
        }
    }
    info.region_id = generator_->region_at(x, y);
    return info;
}

bool WorldTerrain::is_walkable(std::uint32_t map_id, float x, float y) const {
    auto ref = map_id == kContinentMapId ? tile_ref(*generator_, x, y) : std::nullopt;
    if (!ref) return false;
    // Cached chunk: read it. Otherwise ask the generator for 4 corners instead
    // of generating a whole chunk (same answer: marks never change walkability).
    auto data = cache_.find(ref->cx, ref->cy);
    if (!data) return generator_->tile_walkable(ref->tx, ref->ty);
    const TerrainCatalog& catalog = generator_->terrain();
    return catalog.walkable(data->corner(ref->li, ref->lj)) && catalog.walkable(data->corner(ref->li + 1, ref->lj)) &&
           catalog.walkable(data->corner(ref->li, ref->lj + 1)) &&
           catalog.walkable(data->corner(ref->li + 1, ref->lj + 1));
}

bool WorldTerrain::is_swim_tile(std::uint32_t map_id, float x, float y) const {
    auto ref = map_id == kContinentMapId ? tile_ref(*generator_, x, y) : std::nullopt;
    if (!ref) return false;
    auto data = cache_.find(ref->cx, ref->cy);
    if (!data) return generator_->tile_swim(ref->tx, ref->ty);
    const TerrainCatalog& catalog = generator_->terrain();
    return catalog.swim(data->corner(ref->li, ref->lj)) && catalog.swim(data->corner(ref->li + 1, ref->lj)) &&
           catalog.swim(data->corner(ref->li, ref->lj + 1)) && catalog.swim(data->corner(ref->li + 1, ref->lj + 1));
}

bool WorldTerrain::is_dry_land(std::uint32_t map_id, float x, float y) const {
    auto ref = map_id == kContinentMapId ? tile_ref(*generator_, x, y) : std::nullopt;
    if (!ref) return false;
    auto data = cache_.find(ref->cx, ref->cy);
    if (!data) return generator_->tile_is_land(ref->tx, ref->ty);
    const TerrainCatalog& catalog = generator_->terrain();
    for (int j = 0; j <= 1; ++j) {
        for (int i = 0; i <= 1; ++i) {
            const auto corner = data->corner(ref->li + i, ref->lj + j);
            if (!catalog.walkable(corner) || catalog.water(corner)) return false;
        }
    }
    return true;
}

std::uint64_t WorldTerrain::seed(std::uint32_t /*map_id*/) const { return generator_->seed(); }

std::vector<PointOfInterest> WorldTerrain::points_of_interest(std::uint32_t map_id, PoiKind kind) const {
    std::vector<PointOfInterest> out;
    for (const auto& poi : generator_->points_of_interest()) {
        if (poi.map_id == map_id && poi.kind == kind) out.push_back(poi);
    }
    return out;
}

std::optional<PointOfInterest> WorldTerrain::start_location(std::uint8_t race_id) const {
    for (const auto& poi : generator_->points_of_interest()) {
        if (poi.kind == PoiKind::start_location && poi.race_id == race_id) return poi;
    }
    return std::nullopt;
}

std::optional<PointOfInterest> WorldTerrain::nearest_poi(std::uint32_t map_id, PoiKind kind, float x, float y,
                                                         Faction faction) const {
    std::optional<PointOfInterest> best;
    float best_d = std::numeric_limits<float>::max();
    for (const auto& poi : generator_->points_of_interest()) {
        if (poi.map_id != map_id || poi.kind != kind) continue;
        if (poi.faction != faction && poi.faction != Faction::none) continue;
        const float d = (poi.x - x) * (poi.x - x) + (poi.y - y) * (poi.y - y);
        if (d < best_d) {
            best_d = d;
            best = poi;
        }
    }
    return best;
}

std::optional<RegionInfo> WorldTerrain::region(std::uint32_t map_id, std::uint32_t region_id) const {
    const auto& all = generator_->regions();
    if (map_id != kContinentMapId || region_id == 0 || region_id > all.size()) return std::nullopt;
    return all[region_id - 1];
}

std::vector<RegionInfo> WorldTerrain::regions(std::uint32_t map_id) const {
    if (map_id != kContinentMapId) return {};
    return generator_->regions();
}

std::optional<Position> WorldTerrain::find_walkable_near(std::uint32_t map_id, float x, float y,
                                                         float max_radius) const {
    if (map_id != kContinentMapId || !std::isfinite(x) || !std::isfinite(y)) return std::nullopt;
    return generator_->find_land_near(x, y, std::min(max_radius, 256.0f));
}

std::optional<PointOfInterest> WorldTerrain::place(std::string_view key) const {
    const auto* poi = generator_->place(key);
    return poi ? std::optional(*poi) : std::nullopt;
}

std::optional<PointOfInterest> WorldTerrain::place_at(std::uint32_t map_id, float x, float y, float margin) const {
    const auto* poi = map_id == kContinentMapId ? generator_->place_at(x, y, margin) : nullptr;
    return poi ? std::optional(*poi) : std::nullopt;
}

std::optional<Position> WorldTerrain::mark(std::string_view place_key, std::string_view mark, std::uint32_t map_id) const {
    return map_id == kContinentMapId ? generator_->mark(place_key, mark) : std::nullopt;
}

}  // namespace tf::worldgen
