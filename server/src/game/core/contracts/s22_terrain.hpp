// Contract of system 22 (docs/sistemas/22-generacion-del-mundo.md). The owner system implements it and
// provides it in install(); others get it from world.services().get<ITerrain>().
// Adding a method is fine (implement it in the owner, fake it in tests);
// changing or removing one breaks other systems: avoid it.
#pragma once

#include "game/core/entity.hpp"

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace tf {

struct TerrainInfo {
    std::uint8_t biome = 0;
    std::uint8_t tile = 0;
    bool walkable = true;
    bool water = false;
    std::uint32_t region_id = 0;  // Voronoi province
};

// --- Added by system 22 (points of interest and regions) ------------------

// Generated places other systems ask for (17 zones, 07 death, 18 breaches, 02 characters).
enum class PoiKind : std::uint8_t { start_location = 1, capital = 2, graveyard = 3, breach = 4 };

struct PointOfInterest {
    std::uint32_t poi_id = 0;  // stable for (seed, map size, generator version)
    PoiKind kind = PoiKind::start_location;
    std::uint32_t map_id = 0;
    float x = 0.0f, y = 0.0f;  // centre of a walkable land tile
    std::uint32_t region_id = 0;
    Faction faction = Faction::none;  // none = neutral (graveyards of contested regions, breaches)
    std::uint8_t race_id = 0;         // start_location and capital: the race it belongs to
};

// A Voronoi province of the generator (17 adds names and region kinds on top).
struct RegionInfo {
    std::uint32_t region_id = 0;
    std::uint32_t map_id = 0;
    float center_x = 0.0f, center_y = 0.0f;  // a walkable land tile when `land`
    std::uint8_t level = 1;                  // grows with the distance to its faction's home
    Faction faction = Faction::none;         // none = contested (frontier, has a breach)
    bool land = false;                       // false = open sea
};

class ITerrain {
public:
    virtual ~ITerrain() = default;
    virtual TerrainInfo at(std::uint32_t map_id, float x, float y) const = 0;
    virtual bool is_walkable(std::uint32_t map_id, float x, float y) const = 0;
    // The tile that contains (x, y) is water you swim in: its 4 corners are
    // terrains with "swim": true in shared/data/terrain.json (21 halves the speed there).
    virtual bool is_swim_tile(std::uint32_t /*map_id*/, float /*x*/, float /*y*/) const { return false; }
    // Walkable and without any water corner: where land creatures and NPCs
    // stand (08). Same as is_walkable in terrains without water.
    virtual bool is_dry_land(std::uint32_t map_id, float x, float y) const { return is_walkable(map_id, x, y); }
    virtual std::uint64_t seed(std::uint32_t map_id) const = 0;

    // --- Added by system 22. Default bodies so fakes in tests keep compiling. ---
    // Every point of interest of one kind on a map, in poi_id order.
    virtual std::vector<PointOfInterest> points_of_interest(std::uint32_t /*map_id*/, PoiKind /*kind*/) const {
        return {};
    }
    // Where a new character of this race appears (WoW: playercreateinfo).
    virtual std::optional<PointOfInterest> start_location(std::uint8_t /*race_id*/) const { return std::nullopt; }
    // The closest point of that kind whose faction is `faction` or none (e.g. the graveyard for a corpse).
    virtual std::optional<PointOfInterest> nearest_poi(std::uint32_t /*map_id*/, PoiKind /*kind*/, float /*x*/,
                                                       float /*y*/, Faction /*faction*/) const {
        return std::nullopt;
    }
    virtual std::optional<RegionInfo> region(std::uint32_t /*map_id*/, std::uint32_t /*region_id*/) const {
        return std::nullopt;
    }
    virtual std::vector<RegionInfo> regions(std::uint32_t /*map_id*/) const { return {}; }
    // The centre of the closest walkable land tile within max_radius tiles (spawns, unstuck).
    virtual std::optional<Position> find_walkable_near(std::uint32_t /*map_id*/, float /*x*/, float /*y*/,
                                                       float /*max_radius*/) const {
        return std::nullopt;
    }
};

}  // namespace tf
