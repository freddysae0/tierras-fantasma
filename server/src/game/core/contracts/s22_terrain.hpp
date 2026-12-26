// Contract of system 22 (docs/sistemas/22-generacion-del-mundo.md). The owner system implements it and
// provides it in install(); others get it from world.services().get<ITerrain>().
// Adding a method is fine (implement it in the owner, fake it in tests);
// changing or removing one breaks other systems: avoid it.
#pragma once

#include "game/core/entity.hpp"

#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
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
enum class PoiKind : std::uint8_t {
    start_location = 1, capital = 2, graveyard = 3, breach = 4,
    // Added for odd/tasks/juego-completo.md. New points go after the old ones, so saved poi_ids stay valid.
    town = 5,      // town_<zone>: inn, post house, vendors, quests
    hamlet = 6,    // hamlet_<zone>
    camp = 7,      // camp_<zone>_<seal|veil>
    dungeon = 8,   // dungeon_<n>_<seal|veil>: an entrance
    landmark = 9,  // poi_<zone>_<name>: places of the story
    port = 10,     // port_<name>: a quay, with the captains of its ships (17)
};
constexpr std::size_t kPoiKindCount = 11;  // to index arrays by PoiKind

struct PointOfInterest {
    std::uint32_t poi_id = 0;  // stable for (seed, map size, generator version)
    PoiKind kind = PoiKind::start_location;
    std::uint32_t map_id = 0;
    float x = 0.0f, y = 0.0f;  // centre of a walkable land tile
    std::uint32_t region_id = 0;
    Faction faction = Faction::none;  // none = neutral (graveyards of contested regions, breaches)
    std::uint8_t race_id = 0;         // start_location and capital: the race it belongs to
    // Stable name that content uses ("city_human", "town_20"): see "Lugares" in
    // odd/tasks/juego-completo.md. Empty for graveyards and breaches.
    std::string key;
    std::string name;                 // shown to the player ("Puerto Borondón"); may be empty
    std::uint8_t continent_id = 0;    // two points of different continents: only by ship. 0 = a world without atlas
};

// A Voronoi province of the generator (17 adds names and region kinds on top).
struct RegionInfo {
    std::uint32_t region_id = 0;
    std::uint32_t map_id = 0;
    float center_x = 0.0f, center_y = 0.0f;  // a walkable land tile when `land`
    std::uint8_t level = 1;                  // grows with the distance to its faction's home
    Faction faction = Faction::none;         // none = contested (frontier, has a breach)
    bool land = false;                       // false = open sea
    std::uint32_t zone_id = 0;               // zone (17) of the designed world; 0 = 17 works it out
    std::uint8_t continent_id = 0;           // of the atlas; 0 = open sea, or a world without atlas
};

// A map that is not generated: a dungeon copy. Its floor is a blueprint, the same
// format as the towns (server/data/s22_worldgen/structures/README.md).
struct StaticMap {
    struct Object {
        std::uint16_t kind = 0;  // id of shared/data/world_objects.json
        float x = 0.0f, y = 0.0f;
    };
    int width_chunks = 1, height_chunks = 1;  // chunks (0, 0) .. (width - 1, height - 1)
    std::uint32_t version = 1;                // of the chunks: a hash of the content (client cache)
    std::uint32_t zone_id = 0;                // zone of the whole map (17)
    std::uint8_t level = 1;
    std::vector<std::uint8_t> corners;        // (width * 64 + 1) x (height * 64 + 1), row by row
    std::vector<Object> objects;
    std::map<std::string, Position> marks;    // named places of the blueprint; map_id 0 in them
    // One per chunk, row by row: a door only sends its own chunk again. Empty = `version` for all.
    std::vector<std::uint32_t> chunk_versions;
};

// A corner of a static map with another terrain (a code of shared/data/terrain.json).
struct CornerPaint {
    int x = 0, y = 0;
    std::string terrain;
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

    // --- Added for odd/tasks/juego-completo.md: named places and static maps ---
    // The place with that key on the continent.
    virtual std::optional<PointOfInterest> place(std::string_view /*key*/) const { return std::nullopt; }
    // A named mark inside a place ("city_human", "bank"), or of a static map if
    // `place_key` is empty and `map_id` is one of them.
    virtual std::optional<Position> mark(std::string_view /*place_key*/, std::string_view /*mark*/,
                                         std::uint32_t /*map_id*/ = 0) const {
        return std::nullopt;
    }
    // The place whose plan covers (x, y), or is at most `margin` tiles away from it (up to 8).
    virtual std::optional<PointOfInterest> place_at(std::uint32_t /*map_id*/, float /*x*/, float /*y*/,
                                                    float /*margin*/ = 0.0f) const {
        return std::nullopt;
    }
    // Reads a blueprint file under server/data ("s25_dungeons/nao.json") as a whole map.
    // nullptr and `error` if it is not valid.
    virtual std::shared_ptr<const StaticMap> load_static_map(std::string_view /*data_path*/, std::string& /*error*/) {
        return nullptr;
    }
    // From now on every method answers for `map_id` with that floor, and its chunks
    // are sent to whoever is on it. False if the id is in use.
    virtual bool add_static_map(std::uint32_t /*map_id*/, std::shared_ptr<const StaticMap> /*map*/) { return false; }
    virtual void remove_static_map(std::uint32_t /*map_id*/) {}
    virtual const StaticMap* static_map(std::uint32_t /*map_id*/) const { return nullptr; }
    // The same floor with some corners painted over (a door that closes), to share
    // between copies. nullptr if a corner is outside or the terrain does not exist.
    virtual std::shared_ptr<const StaticMap> repaint_static_map(const StaticMap& /*map*/,
                                                                const std::vector<CornerPaint>& /*paint*/) const {
        return nullptr;
    }
    // Another floor of the same size for a map in use: whoever is on it gets the
    // chunks that changed. False if the map does not exist or the size is not the same.
    virtual bool replace_static_map(std::uint32_t /*map_id*/, std::shared_ptr<const StaticMap> /*map*/) { return false; }
};

}  // namespace tf
