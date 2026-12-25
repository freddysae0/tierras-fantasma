// Ways round obstacles for creatures (docs/sistemas/08-criaturas-y-pnj.md,
// decision 12, R10): A* over the walkable tiles, only asked for when the
// straight line is cut. Bounded twice: nodes per search and nodes per tick, so
// a crowd stuck behind a wall cannot eat the tick (R24).
#pragma once

#include "game/core/entity.hpp"

#include <cstddef>
#include <cstdint>
#include <functional>
#include <vector>

namespace tf::s08 {

// Answers "can a creature stand on the tile (tile_x, tile_y)?".
using TileWalkableFn = std::function<bool(int tile_x, int tile_y)>;

struct PathPoint {
    float x = 0.0f, y = 0.0f;
};

// Every tile that the segment touches is walkable, except the one it starts on
// (whoever is already standing somewhere may leave it).
bool segment_clear(PathPoint from, PathPoint to, const TileWalkableFn& walkable);

enum class PathResult {
    found,
    none,      // there is no way, or not within max_nodes
    deferred,  // the budget of this tick is spent: ask again on the next one
};

class Pathfinder {
public:
    Pathfinder(std::uint32_t max_nodes, std::uint32_t nodes_per_tick);

    void begin_tick() { budget_ = nodes_per_tick_; }
    // `out`: the points to walk to, one after the other, the last one being
    // `to` (or the closest tile, if `to` itself cannot be stood on). Straight
    // segments between them are clear.
    PathResult find(PathPoint from, PathPoint to, const TileWalkableFn& walkable, std::vector<PathPoint>& out);

    std::uint32_t nodes_left() const { return budget_; }

private:
    static constexpr int kReach = 48;  // tiles around the start
    static constexpr int kSide = 2 * kReach + 1;

    struct Node {
        std::uint32_t search = 0;  // the search that wrote it: no clearing between searches
        float cost = 0.0f;
        std::int32_t parent = -1;
        bool closed = false;
        bool walkable = false;
    };
    struct Open {
        float estimate = 0.0f;
        std::int32_t index = 0;
    };

    std::uint32_t max_nodes_;
    std::uint32_t nodes_per_tick_;
    std::uint32_t budget_;
    std::uint32_t search_ = 0;
    std::vector<Node> nodes_;
    std::vector<Open> open_;
};

}  // namespace tf::s08
