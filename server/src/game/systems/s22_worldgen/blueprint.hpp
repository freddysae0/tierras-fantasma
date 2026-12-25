// Blueprints: hand-made floors as rows of characters (docs/sistemas/22,
// server/data/s22_worldgen/structures/README.md). The same format describes a
// town, stamped over the generated land, and a dungeon, which is a whole map.
//
//   { "name": "Puerto Borondón",
//     "legend": { "#": {"terrain": "wall_stone"}, ".": {"terrain": "cobble"},
//                 "H": {"terrain": "cobble", "object": "build_human_inn"},
//                 "a": {"terrain": "cobble", "mark": "inn"} },
//     "rows": ["####", "#a.#", "#.H#"],
//     "origin": [2, 1],
//     "objects": [{"object": "torch", "x": 1.5, "y": 1}],
//     "marks": {"boss": [2.5, 1.5]} }
//
// A character is one terrain CORNER, the top left one of its tile, because
// terrain lives on corners. A tile can be walked on if its 4 corners can: a
// wall one character thick blocks the two tiles that touch it, and a corridor
// of n walkable characters is n - 1 tiles wide. A space leaves what was there.
#pragma once

#include "game/systems/s22_worldgen/worldgen_data.hpp"

#include <nlohmann/json.hpp>

#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <tuple>
#include <unordered_map>
#include <utility>
#include <vector>

namespace tf::worldgen {

// shared/data/world_objects.json, as far as the server cares.
struct ObjectType {
    std::uint16_t kind = 0;
    int footprint_w = 0, footprint_h = 0;  // tiles; 0 = you walk through it
};

using ObjectTypes = std::unordered_map<std::string, ObjectType>;  // by code

// False (and `error`) if an object is malformed.
bool load_object_types(const nlohmann::json& world_objects_json, ObjectTypes& out, std::string& error);

struct Blueprint {
    static constexpr std::uint8_t kKeep = 255;  // a corner that is not touched

    std::string name;
    int width = 0, height = 0;           // corners
    int origin_x = 0, origin_y = 0;      // the corner that goes on the place's position
    std::vector<std::uint8_t> corners;   // width x height, row by row, kKeep where nothing is painted
    struct Object {
        std::uint16_t kind = 0;
        float x = 0.0f, y = 0.0f;        // local tiles: the centre of its base
    };
    std::vector<Object> objects;
    std::map<std::string, std::pair<float, float>> marks;  // local tiles, centre of the tile

    std::uint8_t corner(int x, int y) const {
        if (x < 0 || y < 0 || x >= width || y >= height) return kKeep;
        return corners[static_cast<std::size_t>(y) * static_cast<std::size_t>(width) + static_cast<std::size_t>(x)];
    }
};

// Paints "foundation" under every object with a footprint, so whether you can
// pass is decided by the ground alone. nullopt (and `error`) if a character is
// not in the legend, a code does not exist, a mark is repeated or a footprint
// falls outside.
std::optional<Blueprint> parse_blueprint(const nlohmann::json& json, const TerrainCatalog& terrain,
                                         const ObjectTypes& objects, std::string& error);

}  // namespace tf::worldgen
