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

class ITerrain {
public:
    virtual ~ITerrain() = default;
    virtual TerrainInfo at(std::uint32_t map_id, float x, float y) const = 0;
    virtual bool is_walkable(std::uint32_t map_id, float x, float y) const = 0;
    virtual std::uint64_t seed(std::uint32_t map_id) const = 0;
};

}  // namespace tf
