// ITerrain for the generated world, with a cache of generated chunks.
//
// The cache is the "grid" of the WoW emulators: a chunk is generated the first
// time somebody needs it and dropped after `unload_delay` without anybody near
// (hysteresis, like TrinityCore's GridCleanUpDelay).
#pragma once

#include "game/core/contracts/s22_terrain.hpp"
#include "game/systems/s22_worldgen/generator.hpp"

#include <cstdint>
#include <functional>
#include <memory>
#include <unordered_map>

namespace tf::worldgen {

// Chunk of a position: floor(x / 64).
std::int32_t chunk_of(float coordinate);

class ChunkCache {
public:
    explicit ChunkCache(const WorldGenerator& generator) : generator_(generator) {}

    // The chunk, generated now if it is not cached. Marks it as needed at now_ms.
    std::shared_ptr<const ChunkData> get(std::int32_t cx, std::int32_t cy, std::uint64_t now_ms);
    // The cached chunk or nullptr (never generates).
    std::shared_ptr<const ChunkData> find(std::int32_t cx, std::int32_t cy) const;
    // Somebody is near: keep it.
    void touch(std::int32_t cx, std::int32_t cy, std::uint64_t now_ms);
    // Drops the chunks nobody needed in the last `delay_ms`. Returns how many.
    std::size_t sweep(std::uint64_t now_ms, std::uint64_t delay_ms);
    std::size_t size() const { return chunks_.size(); }

private:
    struct Entry {
        std::shared_ptr<const ChunkData> data;
        std::uint64_t last_needed_ms = 0;
    };
    static std::uint64_t key(std::int32_t cx, std::int32_t cy) {
        return (static_cast<std::uint64_t>(static_cast<std::uint32_t>(cx)) << 32) | static_cast<std::uint32_t>(cy);
    }
    const WorldGenerator& generator_;
    std::unordered_map<std::uint64_t, Entry> chunks_;
};

class WorldTerrain final : public ITerrain {
public:
    // `clock` returns the world time in ms (World::now_ms in the server).
    WorldTerrain(std::unique_ptr<WorldGenerator> generator, std::function<std::uint64_t()> clock);

    const WorldGenerator& generator() const { return *generator_; }
    ChunkCache& cache() const { return cache_; }
    std::shared_ptr<const ChunkData> chunk(std::int32_t cx, std::int32_t cy) const;

    // --- ITerrain ---
    TerrainInfo at(std::uint32_t map_id, float x, float y) const override;
    bool is_walkable(std::uint32_t map_id, float x, float y) const override;
    bool is_swim_tile(std::uint32_t map_id, float x, float y) const override;
    bool is_dry_land(std::uint32_t map_id, float x, float y) const override;
    std::uint64_t seed(std::uint32_t map_id) const override;
    std::vector<PointOfInterest> points_of_interest(std::uint32_t map_id, PoiKind kind) const override;
    std::optional<PointOfInterest> start_location(std::uint8_t race_id) const override;
    std::optional<PointOfInterest> nearest_poi(std::uint32_t map_id, PoiKind kind, float x, float y,
                                               Faction faction) const override;
    std::optional<RegionInfo> region(std::uint32_t map_id, std::uint32_t region_id) const override;
    std::vector<RegionInfo> regions(std::uint32_t map_id) const override;
    std::optional<Position> find_walkable_near(std::uint32_t map_id, float x, float y, float max_radius) const override;
    std::optional<PointOfInterest> place(std::string_view key) const override;
    std::optional<PointOfInterest> place_at(std::uint32_t map_id, float x, float y, float margin = 0.0f) const override;
    std::optional<Position> mark(std::string_view place_key, std::string_view mark, std::uint32_t map_id = 0) const override;

private:
    std::unique_ptr<WorldGenerator> generator_;
    std::function<std::uint64_t()> clock_;
    mutable ChunkCache cache_;
};

}  // namespace tf::worldgen
