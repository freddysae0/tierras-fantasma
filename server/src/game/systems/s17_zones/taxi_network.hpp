// The network of casas de postas (WoW: TaxiNodes + TaxiPath).
//
// The nodes are not hand placed: the world comes from a seed, so they are the
// points of interest of system 22 (capitals, start locations, breaches,
// towns, camps and ports). The
// routes are built from them with fixed rules, so the same seed always gives
// the same network:
//   - every start location <-> the closest capital of its faction;
//   - the capitals of each faction joined in a tree, closest first (Prim);
//   - every breach <-> the closest capital of each faction (or camp, if the
//     continent has no capitals);
//   - every town, camp and port <-> the closest capital of its faction, and all
//     of them joined in a tree too, so the next town is not a trip by the capital.
// No route crosses the sea: that is what the ships (ships.hpp) are for.
#pragma once

#include "game/core/contracts/s22_terrain.hpp"

#include <cstdint>
#include <functional>
#include <string>
#include <utility>
#include <vector>

namespace tf::zones {

struct TaxiNode {
    std::uint32_t node_id = 0;  // poi_id of the point of interest
    std::string name;
    Faction faction = Faction::none;  // none = neutral, anyone can use it
    Position position;
};

class TaxiNetwork {
public:
    // `name_of` gives the name shown to players (for example "Postas de <zone>").
    static TaxiNetwork build(const std::vector<PointOfInterest>& pois,
                             const std::function<std::string(const PointOfInterest&)>& name_of);

    const std::vector<TaxiNode>& nodes() const { return nodes_; }
    const std::vector<std::pair<std::uint32_t, std::uint32_t>>& edges() const { return edges_; }
    const TaxiNode* node(std::uint32_t node_id) const;
    // The closest node to `position` within max_distance tiles (same map), or nullptr.
    const TaxiNode* nearest(const Position& position, float max_distance) const;

    // Shortest route (by length) from -> to, through nodes where usable() is
    // true (from and to included). Empty if there is none.
    std::vector<std::uint32_t> route(std::uint32_t from, std::uint32_t to,
                                     const std::function<bool(const TaxiNode&)>& usable) const;
    float length(const std::vector<std::uint32_t>& route) const;

private:
    void connect(std::uint32_t a, std::uint32_t b);

    std::vector<TaxiNode> nodes_;
    std::vector<std::pair<std::uint32_t, std::uint32_t>> edges_;
};

float tile_distance(const Position& a, const Position& b);

}  // namespace tf::zones
