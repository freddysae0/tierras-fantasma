#include "game/systems/s08_creatures/pathfinder.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <limits>

namespace tf::s08 {

namespace {

constexpr float kDiagonal = 1.41421356f;

int tile_of(float v) { return static_cast<int>(std::floor(v)); }

float centre_of(int tile) { return static_cast<float>(tile) + 0.5f; }

}  // namespace

// Walks the grid from border to border. Through an exact corner it asks for the
// two tiles beside it as well: nobody squeezes between two walls.
bool segment_clear(PathPoint from, PathPoint to, const TileWalkableFn& walkable) {
    int x = tile_of(from.x), y = tile_of(from.y);
    const int end_x = tile_of(to.x), end_y = tile_of(to.y);
    const float dx = to.x - from.x, dy = to.y - from.y;
    const int step_x = dx > 0 ? 1 : -1, step_y = dy > 0 ? 1 : -1;
    constexpr float kNever = std::numeric_limits<float>::infinity();
    const float delta_x = dx != 0 ? std::abs(1.0f / dx) : kNever;
    const float delta_y = dy != 0 ? std::abs(1.0f / dy) : kNever;
    float next_x = dx != 0 ? (dx > 0 ? static_cast<float>(x) + 1.0f - from.x : from.x - static_cast<float>(x)) * delta_x : kNever;
    float next_y = dy != 0 ? (dy > 0 ? static_cast<float>(y) + 1.0f - from.y : from.y - static_cast<float>(y)) * delta_y : kNever;
    int left = std::abs(end_x - x) + std::abs(end_y - y);
    while (left > 0) {
        if (std::abs(next_x - next_y) < 1e-5f && left >= 2) {
            if (!walkable(x + step_x, y) || !walkable(x, y + step_y)) return false;
            x += step_x;
            y += step_y;
            next_x += delta_x;
            next_y += delta_y;
            left -= 2;
        } else if (next_x < next_y) {
            x += step_x;
            next_x += delta_x;
            --left;
        } else {
            y += step_y;
            next_y += delta_y;
            --left;
        }
        if (!walkable(x, y)) return false;
    }
    return true;
}

Pathfinder::Pathfinder(std::uint32_t max_nodes, std::uint32_t nodes_per_tick)
    : max_nodes_(max_nodes), nodes_per_tick_(nodes_per_tick), budget_(nodes_per_tick),
      nodes_(static_cast<std::size_t>(kSide) * kSide) {}

PathResult Pathfinder::find(PathPoint from, PathPoint to, const TileWalkableFn& walkable, std::vector<PathPoint>& out) {
    out.clear();
    if (budget_ == 0) return PathResult::deferred;
    const int origin_x = tile_of(from.x) - kReach, origin_y = tile_of(from.y) - kReach;
    const int goal_x = tile_of(to.x) - origin_x, goal_y = tile_of(to.y) - origin_y;
    if (goal_x < 0 || goal_y < 0 || goal_x >= kSide || goal_y >= kSide) return PathResult::none;

    ++search_;
    auto node_at = [&](int x, int y) -> Node& {
        Node& node = nodes_[static_cast<std::size_t>(y) * kSide + static_cast<std::size_t>(x)];
        if (node.search != search_) {
            node = {search_, std::numeric_limits<float>::max(), -1, false, walkable(origin_x + x, origin_y + y)};
        }
        return node;
    };
    // If the goal cannot be stood on (something pushed the target there), next to it will do.
    const bool exact = node_at(goal_x, goal_y).walkable;
    auto is_goal = [&](int x, int y) {
        return exact ? x == goal_x && y == goal_y : std::abs(x - goal_x) <= 1 && std::abs(y - goal_y) <= 1;
    };
    auto estimate = [&](int x, int y) {
        const auto dx = static_cast<float>(std::abs(x - goal_x)), dy = static_cast<float>(std::abs(y - goal_y));
        return std::max(dx, dy) + (kDiagonal - 1.0f) * std::min(dx, dy);
    };
    auto later = [](const Open& a, const Open& b) { return a.estimate > b.estimate; };

    open_.clear();
    node_at(kReach, kReach).cost = 0.0f;
    open_.push_back({estimate(kReach, kReach), kReach * kSide + kReach});
    std::int32_t reached = -1;
    for (std::uint32_t visited = 0; !open_.empty() && visited < max_nodes_;) {
        std::pop_heap(open_.begin(), open_.end(), later);
        const std::int32_t index = open_.back().index;
        open_.pop_back();
        const int x = index % kSide, y = index / kSide;
        Node& node = node_at(x, y);
        if (node.closed) continue;
        node.closed = true;
        ++visited;
        if (budget_ > 0) --budget_;
        if (is_goal(x, y)) {
            reached = index;
            break;
        }
        for (int j = -1; j <= 1; ++j) {
            for (int i = -1; i <= 1; ++i) {
                const int nx = x + i, ny = y + j;
                if ((i == 0 && j == 0) || nx < 0 || ny < 0 || nx >= kSide || ny >= kSide) continue;
                Node& next = node_at(nx, ny);
                if (next.closed || !next.walkable) continue;
                // No cutting corners: both tiles beside a diagonal have to be free.
                const bool diagonal = i != 0 && j != 0;
                if (diagonal && (!node_at(x + i, y).walkable || !node_at(x, y + j).walkable)) continue;
                const float cost = node.cost + (diagonal ? kDiagonal : 1.0f);
                if (cost >= next.cost) continue;
                next.cost = cost;
                next.parent = index;
                open_.push_back({cost + estimate(nx, ny), ny * kSide + nx});
                std::push_heap(open_.begin(), open_.end(), later);
            }
        }
    }
    if (reached < 0) return PathResult::none;

    std::vector<PathPoint> tiles;  // from the goal back to the start
    for (std::int32_t at = reached; at >= 0; at = nodes_[static_cast<std::size_t>(at)].parent) {
        tiles.push_back({centre_of(origin_x + at % kSide), centre_of(origin_y + at / kSide)});
    }
    std::reverse(tiles.begin(), tiles.end());
    if (exact) tiles.back() = to;

    // Only the turns that are needed: from each one, the last tile in a clear straight line.
    PathPoint from_here = from;
    for (std::size_t i = 1; i < tiles.size(); ++i) {
        if (i + 1 < tiles.size() && segment_clear(from_here, tiles[i + 1], walkable)) continue;
        out.push_back(tiles[i]);
        from_here = tiles[i];
    }
    if (out.empty()) out.push_back(tiles.back());
    return PathResult::found;
}

}  // namespace tf::s08
