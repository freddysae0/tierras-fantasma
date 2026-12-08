// Helpers shared by the tests of system 22.
#pragma once

#include "game/systems/s22_worldgen/world_terrain.hpp"
#include "tests/support/test_world.hpp"

#include <stdexcept>

namespace tf::worldgen::test {

// The ITerrain of a TestWorld with s22_worldgen installed.
inline WorldTerrain& terrain_of(tf::test::TestWorld& tw) {
    auto* terrain = dynamic_cast<WorldTerrain*>(tw.world().services().get<ITerrain>());
    if (!terrain) throw std::runtime_error("s22_worldgen is not providing ITerrain");
    return *terrain;
}

inline bool same_chunk(const ChunkData& a, const ChunkData& b) {
    if (a.corners != b.corners || a.version != b.version || a.decal_seed != b.decal_seed) return false;
    if (a.objects.size() != b.objects.size()) return false;
    for (std::size_t i = 0; i < a.objects.size(); ++i) {
        if (a.objects[i].kind != b.objects[i].kind || a.objects[i].x != b.objects[i].x || a.objects[i].y != b.objects[i].y) {
            return false;
        }
    }
    return true;
}

}  // namespace tf::worldgen::test
