#include "game/systems/s17_zones/taxi_network.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <map>
#include <set>

namespace tf::zones {

float tile_distance(const Position& a, const Position& b) {
    if (a.map_id != b.map_id) return std::numeric_limits<float>::infinity();
    return std::hypot(a.x - b.x, a.y - b.y);
}

namespace {

Position position_of(const PointOfInterest& poi) {
    Position p;
    p.map_id = poi.map_id;
    p.x = poi.x;
    p.y = poi.y;
    return p;
}

// Over the land: nobody rides a horse across the sea.
float by_land(const PointOfInterest& a, const PointOfInterest& b) {
    if (a.continent_id != b.continent_id) return std::numeric_limits<float>::infinity();
    return tile_distance(position_of(a), position_of(b));
}

// The closest capital of `faction` to `from` (none if there is no capital of that faction).
const PointOfInterest* closest_capital(const std::vector<const PointOfInterest*>& capitals, const PointOfInterest& from,
                                       Faction faction) {
    const PointOfInterest* best = nullptr;
    float best_distance = std::numeric_limits<float>::infinity();
    for (const auto* capital : capitals) {
        if (capital->faction != faction) continue;
        const float d = by_land(from, *capital);
        if (d < best_distance) {
            best = capital;
            best_distance = d;
        }
    }
    return best;
}

}  // namespace

void TaxiNetwork::connect(std::uint32_t a, std::uint32_t b) {
    if (a == b) return;
    const auto edge = std::minmax(a, b);
    if (std::find(edges_.begin(), edges_.end(), std::pair(edge.first, edge.second)) == edges_.end()) {
        edges_.emplace_back(edge.first, edge.second);
    }
}

TaxiNetwork TaxiNetwork::build(const std::vector<PointOfInterest>& pois,
                               const std::function<std::string(const PointOfInterest&)>& name_of) {
    TaxiNetwork network;
    std::vector<const PointOfInterest*> capitals, starts, breaches, stops;
    for (const auto& poi : pois) {
        if (poi.kind == PoiKind::capital) capitals.push_back(&poi);
        else if (poi.kind == PoiKind::start_location) starts.push_back(&poi);
        else if (poi.kind == PoiKind::breach) breaches.push_back(&poi);
        else if (poi.kind == PoiKind::town || poi.kind == PoiKind::camp || poi.kind == PoiKind::port) stops.push_back(&poi);
        else continue;
        network.nodes_.push_back({poi.poi_id, name_of(poi), poi.faction, position_of(poi)});
    }

    for (const auto* start : starts) {
        if (const auto* capital = closest_capital(capitals, *start, start->faction)) {
            network.connect(start->poi_id, capital->poi_id);
        }
    }
    // Prim's tree over the places a faction can use, one for each continent.
    auto join = [&](const std::vector<const PointOfInterest*>& places, Faction faction) {
        std::vector<const PointOfInterest*> left;
        for (const auto* c : places) {
            if (c->faction == faction || c->faction == Faction::none) left.push_back(c);
        }
        if (left.empty()) return;
        std::vector<const PointOfInterest*> joined{left.front()};
        left.erase(left.begin());
        while (!left.empty()) {
            float best = std::numeric_limits<float>::infinity();
            std::size_t best_left = 0;
            const PointOfInterest* best_joined = nullptr;
            for (std::size_t i = 0; i < left.size(); ++i) {
                for (const auto* j : joined) {
                    const float d = by_land(*left[i], *j);
                    if (d < best) {
                        best = d;
                        best_left = i;
                        best_joined = j;
                    }
                }
            }
            if (!best_joined) {  // the rest is on another continent, or map: a new tree
                joined.push_back(left.front());
                left.erase(left.begin());
                continue;
            }
            network.connect(left[best_left]->poi_id, best_joined->poi_id);
            joined.push_back(left[best_left]);
            left.erase(left.begin() + static_cast<std::ptrdiff_t>(best_left));
        }
    };
    for (Faction faction : {Faction::seal, Faction::veil}) {
        join(capitals, faction);
        join(stops, faction);
    }
    for (const auto* stop : stops) {
        for (Faction faction : {Faction::seal, Faction::veil}) {
            if (stop->faction != faction && stop->faction != Faction::none) continue;
            if (const auto* capital = closest_capital(capitals, *stop, faction)) network.connect(stop->poi_id, capital->poi_id);
        }
    }
    for (const auto* breach : breaches) {
        for (Faction faction : {Faction::seal, Faction::veil}) {
            if (const auto* capital = closest_capital(capitals, *breach, faction)) {
                network.connect(breach->poi_id, capital->poi_id);
                continue;
            }
            const PointOfInterest* closest = nullptr;  // no capitals here: its closest camp or port
            for (const auto* stop : stops) {
                if (stop->faction != faction && stop->faction != Faction::none) continue;
                if (by_land(*breach, *stop) < (closest ? by_land(*breach, *closest) : std::numeric_limits<float>::infinity())) closest = stop;
            }
            if (closest) network.connect(breach->poi_id, closest->poi_id);
        }
    }
    return network;
}

const TaxiNode* TaxiNetwork::node(std::uint32_t node_id) const {
    auto it = std::find_if(nodes_.begin(), nodes_.end(), [&](const TaxiNode& n) { return n.node_id == node_id; });
    return it == nodes_.end() ? nullptr : &*it;
}

const TaxiNode* TaxiNetwork::nearest(const Position& position, float max_distance) const {
    const TaxiNode* best = nullptr;
    float best_distance = max_distance;
    for (const auto& node : nodes_) {
        const float d = tile_distance(position, node.position);
        if (d <= best_distance) {
            best = &node;
            best_distance = d;
        }
    }
    return best;
}

std::vector<std::uint32_t> TaxiNetwork::route(std::uint32_t from, std::uint32_t to,
                                              const std::function<bool(const TaxiNode&)>& usable) const {
    const TaxiNode* start = node(from);
    const TaxiNode* goal = node(to);
    if (!start || !goal || from == to || !usable(*start) || !usable(*goal)) return {};

    // Dijkstra: few nodes (tens), a simple O(n^2) version is enough and readable.
    std::map<std::uint32_t, float> distance{{from, 0.0f}};
    std::map<std::uint32_t, std::uint32_t> previous;
    std::set<std::uint32_t> done;
    while (true) {
        std::uint32_t current = 0;
        float best = std::numeric_limits<float>::infinity();
        for (const auto& [id, d] : distance) {
            if (!done.contains(id) && d < best) {
                best = d;
                current = id;
            }
        }
        if (best == std::numeric_limits<float>::infinity()) return {};  // nothing reachable left
        if (current == to) break;
        done.insert(current);
        for (const auto& [a, b] : edges_) {
            if (a != current && b != current) continue;
            const std::uint32_t next = a == current ? b : a;
            const TaxiNode* next_node = node(next);
            if (!next_node || done.contains(next) || !usable(*next_node)) continue;
            const float candidate = best + tile_distance(node(current)->position, next_node->position);
            auto it = distance.find(next);
            if (it == distance.end() || candidate < it->second) {
                distance[next] = candidate;
                previous[next] = current;
            }
        }
    }
    std::vector<std::uint32_t> path{to};
    while (path.back() != from) path.push_back(previous.at(path.back()));
    std::reverse(path.begin(), path.end());
    return path;
}

float TaxiNetwork::length(const std::vector<std::uint32_t>& route) const {
    float total = 0.0f;
    for (std::size_t i = 1; i < route.size(); ++i) {
        total += tile_distance(node(route[i - 1])->position, node(route[i])->position);
    }
    return total;
}

}  // namespace tf::zones
