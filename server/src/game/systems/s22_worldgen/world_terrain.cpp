#include "game/systems/s22_worldgen/world_terrain.hpp"

#include "common/metrics.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdlib>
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

// The centre of the closest dry tile, in growing square rings.
std::optional<Position> find_static_land(const WorldTerrain& terrain, std::uint32_t map_id, float x, float y,
                                         float max_radius) {
    const float cx = std::floor(x) + 0.5f, cy = std::floor(y) + 0.5f;
    const int limit = static_cast<int>(std::min(max_radius, 256.0f));
    std::optional<Position> best;
    float best_d = std::numeric_limits<float>::max();
    for (int radius = 0; radius <= limit; ++radius) {
        if (best && static_cast<float>(radius) - 0.5f > best_d) break;  // the next rings are all further
        for (int dy = -radius; dy <= radius; ++dy) {
            for (int dx = -radius; dx <= radius; ++dx) {
                if (std::max(std::abs(dx), std::abs(dy)) != radius) continue;
                const float tx = cx + static_cast<float>(dx), ty = cy + static_cast<float>(dy);
                const float d = std::hypot(tx - x, ty - y);
                if (d >= best_d || !terrain.is_dry_land(map_id, tx, ty)) continue;
                best_d = d;
                best = Position{map_id, tx, ty, Facing::south};
            }
        }
    }
    return best;
}

}  // namespace

TerrainInfo WorldTerrain::at(std::uint32_t map_id, float x, float y) const {
    if (map_id != kContinentMapId) {
        const auto tile = static_tile(map_id, x, y);
        TerrainInfo info;
        info.walkable = false;
        if (!tile) return info;
        const TerrainCatalog& catalog = generator_->terrain();
        info.tile = tile->front();
        info.water = catalog.water(info.tile);
        info.walkable = std::all_of(tile->begin(), tile->end(), [&](auto id) { return catalog.walkable(id); });
        return info;
    }
    TerrainInfo info;
    auto ref = tile_ref(*generator_, x, y);
    if (!ref) {
        info.walkable = false;
        info.water = true;
        return info;
    }
    info.region_id = generator_->region_at(x, y);
    // As in is_walkable: a chunk nobody needs is not generated for one tile.
    auto data = cache_.find(ref->cx, ref->cy);
    const TerrainCatalog& catalog = generator_->terrain();
    if (!data) {
        const CornerSample corner = generator_->ground_corner(ref->tx, ref->ty);
        info.tile = corner.terrain;
        info.biome = corner.biome;
        info.water = catalog.water(info.tile);
        info.walkable = generator_->tile_walkable(ref->tx, ref->ty);
        return info;
    }
    info.tile = data->corner(ref->li, ref->lj);
    info.biome = data->biome(ref->li, ref->lj);
    info.water = catalog.water(info.tile);
    info.walkable = true;
    for (int j = 0; j <= 1; ++j) {
        for (int i = 0; i <= 1; ++i) {
            if (!catalog.walkable(data->corner(ref->li + i, ref->lj + j))) info.walkable = false;
        }
    }
    return info;
}

bool WorldTerrain::is_walkable(std::uint32_t map_id, float x, float y) const {
    if (map_id != kContinentMapId) {
        const auto tile = static_tile(map_id, x, y);
        return tile && std::all_of(tile->begin(), tile->end(), [&](auto id) { return generator_->terrain().walkable(id); });
    }
    auto ref = tile_ref(*generator_, x, y);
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
    if (map_id != kContinentMapId) {
        const auto tile = static_tile(map_id, x, y);
        return tile && std::all_of(tile->begin(), tile->end(), [&](auto id) { return generator_->terrain().swim(id); });
    }
    auto ref = tile_ref(*generator_, x, y);
    if (!ref) return false;
    auto data = cache_.find(ref->cx, ref->cy);
    if (!data) return generator_->tile_swim(ref->tx, ref->ty);
    const TerrainCatalog& catalog = generator_->terrain();
    return catalog.swim(data->corner(ref->li, ref->lj)) && catalog.swim(data->corner(ref->li + 1, ref->lj)) &&
           catalog.swim(data->corner(ref->li, ref->lj + 1)) && catalog.swim(data->corner(ref->li + 1, ref->lj + 1));
}

bool WorldTerrain::is_dry_land(std::uint32_t map_id, float x, float y) const {
    if (map_id != kContinentMapId) {
        const auto tile = static_tile(map_id, x, y);
        return tile && std::all_of(tile->begin(), tile->end(), [&](auto id) {
            return generator_->terrain().walkable(id) && !generator_->terrain().water(id);
        });
    }
    auto ref = tile_ref(*generator_, x, y);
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
    const PointOfInterest* best = nullptr;
    float best_d = std::numeric_limits<float>::max();
    for (const auto& poi : generator_->points_of_interest()) {
        if (poi.map_id != map_id || poi.kind != kind) continue;
        if (poi.faction != faction && poi.faction != Faction::none) continue;
        const float d = (poi.x - x) * (poi.x - x) + (poi.y - y) * (poi.y - y);
        if (d < best_d) {
            best_d = d;
            best = &poi;
        }
    }
    return best ? std::optional(*best) : std::nullopt;
}

std::optional<RegionInfo> WorldTerrain::region(std::uint32_t map_id, std::uint32_t region_id) const {
    // A static map is one region without number: nothing to discover, but it has a level.
    if (const StaticMap* map = static_map(map_id)) {
        if (region_id != 0) return std::nullopt;
        RegionInfo info;
        info.map_id = map_id;
        info.level = map->level;
        info.land = true;
        return info;
    }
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
    if (static_map(map_id) && std::isfinite(x) && std::isfinite(y)) return find_static_land(*this, map_id, x, y, max_radius);
    if (map_id != kContinentMapId || !std::isfinite(x) || !std::isfinite(y)) return std::nullopt;
    return generator_->find_land_near(x, y, std::min(max_radius, 256.0f));
}

// --------------------------------------------------------- static maps ---

namespace {

int corner_columns(const StaticMap& map) { return map.width_chunks * kChunkTiles + 1; }
int corner_rows(const StaticMap& map) { return map.height_chunks * kChunkTiles + 1; }

std::size_t corner_index(const StaticMap& map, int x, int y) {
    return static_cast<std::size_t>(y) * static_cast<std::size_t>(corner_columns(map)) + static_cast<std::size_t>(x);
}

std::size_t chunk_index(const StaticMap& map, std::int32_t cx, std::int32_t cy) {
    return static_cast<std::size_t>(cy) * static_cast<std::size_t>(map.width_chunks) + static_cast<std::size_t>(cx);
}

bool in_static_chunk(const StaticMap::Object& object, std::int32_t cx, std::int32_t cy) {
    return chunk_of(object.x) == cx && chunk_of(object.y) == cy;
}

struct Fnv {
    std::uint32_t value = 2166136261u;
    void add(std::uint32_t v) {
        for (int i = 0; i < 4; ++i) value = (value ^ ((v >> (8 * i)) & 0xFF)) * 16777619u;
    }
    // Hundredths of a tile: the same on every machine.
    void add(float v) { add(static_cast<std::uint32_t>(std::lround(v * 100.0f))); }
};

// The versions come from what the client draws and keeps: another floor, another version.
void compute_versions(StaticMap& map) {
    Fnv whole;
    map.chunk_versions.clear();
    for (std::int32_t cy = 0; cy < map.height_chunks; ++cy) {
        for (std::int32_t cx = 0; cx < map.width_chunks; ++cx) {
            Fnv hash;
            for (int j = 0; j <= kChunkTiles; ++j) {
                for (int i = 0; i <= kChunkTiles; ++i) {
                    hash.add(std::uint32_t{map.corners[corner_index(map, cx * kChunkTiles + i, cy * kChunkTiles + j)]});
                }
            }
            for (const auto& object : map.objects) {
                if (!in_static_chunk(object, cx, cy)) continue;
                hash.add(std::uint32_t{object.kind});
                hash.add(object.x);
                hash.add(object.y);
            }
            map.chunk_versions.push_back(hash.value);
            whole.add(hash.value);
        }
    }
    map.version = whole.value;
}

}  // namespace

void WorldTerrain::set_blueprint_source(std::filesystem::path data_dir, ObjectTypes objects) {
    data_dir_ = std::move(data_dir);
    objects_ = std::move(objects);
}

std::optional<std::array<std::uint8_t, 4>> WorldTerrain::static_tile(std::uint32_t map_id, float x, float y) const {
    const StaticMap* map = static_map(map_id);
    if (!map || !std::isfinite(x) || !std::isfinite(y)) return std::nullopt;
    if (x < 0.0f || y < 0.0f || x >= static_cast<float>(corner_columns(*map) - 1) ||
        y >= static_cast<float>(corner_rows(*map) - 1)) {
        return std::nullopt;
    }
    const auto at = corner_index(*map, static_cast<int>(x), static_cast<int>(y));
    const auto below = at + static_cast<std::size_t>(corner_columns(*map));
    return std::array{map->corners[at], map->corners[at + 1], map->corners[below], map->corners[below + 1]};
}

std::optional<std::uint32_t> WorldTerrain::chunk_version(std::uint32_t map_id, std::int32_t cx, std::int32_t cy) const {
    if (map_id == kContinentMapId) {
        if (!generator_->chunk_in_map(cx, cy)) return std::nullopt;
        return generator_->chunk_version();
    }
    const StaticMap* map = static_map(map_id);
    if (!map || cx < 0 || cy < 0 || cx >= map->width_chunks || cy >= map->height_chunks) return std::nullopt;
    const auto index = chunk_index(*map, cx, cy);
    return index < map->chunk_versions.size() ? map->chunk_versions[index] : map->version;
}

std::shared_ptr<const ChunkData> WorldTerrain::chunk(std::uint32_t map_id, std::int32_t cx, std::int32_t cy) const {
    if (map_id == kContinentMapId) return chunk(cx, cy);
    const auto version = chunk_version(map_id, cx, cy);
    if (!version) return nullptr;
    const StaticMap& map = *static_map(map_id);
    auto data = std::make_shared<ChunkData>();
    data->map_id = map_id;
    data->cx = cx;
    data->cy = cy;
    data->version = *version;
    data->decal_seed = *version;
    for (int j = 0; j <= kChunkTiles; ++j) {
        const auto row = map.corners.begin() + static_cast<std::ptrdiff_t>(corner_index(map, cx * kChunkTiles, cy * kChunkTiles + j));
        std::copy_n(row, kChunkCorners, data->corners.begin() + j * kChunkCorners);
    }
    for (const auto& object : map.objects) {
        if (in_static_chunk(object, cx, cy)) data->objects.push_back({object.kind, object.x, object.y});
    }
    return data;
}

std::shared_ptr<const StaticMap> WorldTerrain::load_static_map(std::string_view data_path, std::string& error) {
    const auto json = read_json_file(data_dir_ / data_path, error);
    if (!json) return nullptr;
    const auto blueprint = parse_blueprint(*json, generator_->terrain(), objects_, error);
    if (!blueprint) return nullptr;
    const auto nothing = generator_->terrain().find("void");
    if (!nothing) {
        error = "terrain \"void\" is missing";
        return nullptr;
    }

    auto map = std::make_shared<StaticMap>();
    const auto chunks_for = [](int corners) { return std::max(1, (corners - 1 + kChunkTiles - 1) / kChunkTiles); };
    map->width_chunks = chunks_for(blueprint->width);
    map->height_chunks = chunks_for(blueprint->height);
    try {
        map->zone_id = json->value("zone_id", 0u);
        map->level = json->value("min_level", std::uint8_t{1});
    } catch (const nlohmann::json::exception& e) {
        error = blueprint->name + ": " + e.what();
        return nullptr;
    }
    map->corners.assign(static_cast<std::size_t>(corner_columns(*map)) * static_cast<std::size_t>(corner_rows(*map)), *nothing);
    for (int y = 0; y < blueprint->height; ++y) {
        for (int x = 0; x < blueprint->width; ++x) {
            const auto id = blueprint->corner(x, y);
            if (id != Blueprint::kKeep) map->corners[corner_index(*map, x, y)] = id;
        }
    }
    for (const auto& object : blueprint->objects) map->objects.push_back({object.kind, object.x, object.y});
    for (const auto& [name, at] : blueprint->marks) map->marks[name] = Position{0, at.first, at.second, Facing::south};
    for (std::int32_t cy = 0; cy < map->height_chunks; ++cy) {
        for (std::int32_t cx = 0; cx < map->width_chunks; ++cx) {
            const auto count = std::count_if(map->objects.begin(), map->objects.end(),
                                             [&](const auto& object) { return in_static_chunk(object, cx, cy); });
            if (static_cast<std::size_t>(count) > kMaxObjectsPerChunk) {
                error = blueprint->name + ": more than 255 objects in chunk (" + std::to_string(cx) + ", " + std::to_string(cy) + ")";
                return nullptr;
            }
        }
    }
    compute_versions(*map);
    return map;
}

bool WorldTerrain::add_static_map(std::uint32_t map_id, std::shared_ptr<const StaticMap> map) {
    if (map_id == kContinentMapId || !map || map->width_chunks < 1 || map->height_chunks < 1) return false;
    if (map->corners.size() != static_cast<std::size_t>(corner_columns(*map)) * static_cast<std::size_t>(corner_rows(*map))) {
        return false;
    }
    return static_maps_.emplace(map_id, std::move(map)).second;
}

void WorldTerrain::remove_static_map(std::uint32_t map_id) { static_maps_.erase(map_id); }

const StaticMap* WorldTerrain::static_map(std::uint32_t map_id) const {
    const auto it = static_maps_.find(map_id);
    return it == static_maps_.end() ? nullptr : it->second.get();
}

std::shared_ptr<const StaticMap> WorldTerrain::repaint_static_map(const StaticMap& map,
                                                                  const std::vector<CornerPaint>& paint) const {
    auto copy = std::make_shared<StaticMap>(map);
    for (const auto& corner : paint) {
        const auto id = generator_->terrain().find(corner.terrain);
        if (!id || corner.x < 0 || corner.y < 0 || corner.x >= corner_columns(map) || corner.y >= corner_rows(map)) return nullptr;
        copy->corners[corner_index(map, corner.x, corner.y)] = *id;
    }
    compute_versions(*copy);
    return copy;
}

bool WorldTerrain::replace_static_map(std::uint32_t map_id, std::shared_ptr<const StaticMap> map) {
    const auto it = static_maps_.find(map_id);
    if (it == static_maps_.end() || !map || map->width_chunks != it->second->width_chunks ||
        map->height_chunks != it->second->height_chunks || map->corners.size() != it->second->corners.size()) {
        return false;
    }
    if (it->second == map) return true;
    it->second = std::move(map);
    if (map_changed_) map_changed_(map_id);
    return true;
}

std::optional<PointOfInterest> WorldTerrain::place(std::string_view key) const {
    const auto* poi = generator_->place(key);
    return poi ? std::optional(*poi) : std::nullopt;
}

std::optional<PointOfInterest> WorldTerrain::place_at(std::uint32_t map_id, float x, float y, float margin) const {
    const auto* poi = map_id == kContinentMapId ? generator_->place_at(x, y, margin) : nullptr;
    return poi ? std::optional(*poi) : std::nullopt;
}

// A static map is one place: its marks need no key.
std::optional<Position> WorldTerrain::mark(std::string_view place_key, std::string_view mark, std::uint32_t map_id) const {
    if (map_id == kContinentMapId) return generator_->mark(place_key, mark);
    const StaticMap* map = place_key.empty() ? static_map(map_id) : nullptr;
    if (!map) return std::nullopt;
    const auto it = map->marks.find(std::string(mark));
    if (it == map->marks.end()) return std::nullopt;
    Position at = it->second;
    at.map_id = map_id;
    return at;
}

}  // namespace tf::worldgen
