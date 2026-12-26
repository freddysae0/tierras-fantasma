// The ships between continents (docs/sistemas/17, R26-R27): where every ship
// is at any moment. Pure arithmetic over the clock of the world, no state.
//
// Like the boats of WoW: two ships per route crossing each other, always on
// time. A ship leaves one port, sails its lane out to the open sea, appears at
// the end of the lane of the other port, sails in and waits for passengers.
#pragma once

#include "game/core/entity.hpp"

#include <nlohmann/json.hpp>

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace tf::zones {

struct ShipEnd {
    std::string port;              // key of the place (22)
    int jetty = 1;                 // its marks are pier_<jetty> and captain_<jetty>
    std::vector<Position> lane;    // from the berth to the open sea
    float length = 0.0f;
};

struct ShipRoute {
    std::uint32_t id = 0;
    std::array<ShipEnd, 2> ends;
};

struct ShipLines {
    std::uint64_t every_ms = 60000;    // one ship leaves each port this often
    std::uint64_t stagger_ms = 0;      // the routes do not leave all at once
    float speed = 7.0f;                // tiles per second
    float board_radius = 26.0f;        // tiles from the jetty when it leaves
    std::uint32_t ship_entry = 0;      // the creature (08) seen as the ship
    std::vector<ShipRoute> routes;

    const ShipRoute* find(std::uint32_t route_id) const;
};

constexpr int kShipsPerRoute = 2;

struct ShipState {
    int from = 0;            // the end it left (or is about to leave, if moored: 1 - to)
    int to = 1;
    std::uint64_t voyage = 0;  // number of this crossing: changes when it leaves
    bool moored = false;     // already at `to`
    bool out_at_sea = false;   // on the lane of `to`: it has crossed
    Position position;
};

// Where ship 0 or 1 of a route is.
ShipState ship_at(const ShipLines& lines, const ShipRoute& route, int ship, std::uint64_t now_ms);
// Milliseconds until the next ship leaves (the same for both ports).
std::uint64_t next_departure_ms(const ShipLines& lines, const ShipRoute& route, std::uint64_t now_ms);
// How long a crossing takes, from jetty to jetty.
std::uint64_t crossing_ms(const ShipLines& lines, const ShipRoute& route);

// nullopt and `error` set if anything is missing or inconsistent.
std::optional<ShipLines> parse_ship_lines(const nlohmann::json& ships, std::string& error);

}  // namespace tf::zones
