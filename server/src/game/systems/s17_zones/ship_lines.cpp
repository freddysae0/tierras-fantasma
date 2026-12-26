#include "game/systems/s17_zones/ship_lines.hpp"

#include "game/systems/s17_zones/taxi_network.hpp"

#include <algorithm>
#include <cmath>

namespace tf::zones {

namespace {

// The clock of a route, moved so that it leaves on every multiple of every_ms.
std::uint64_t route_clock(const ShipLines& lines, const ShipRoute& route, std::uint64_t now_ms) {
    return now_ms + lines.every_ms - route.id * lines.stagger_ms % lines.every_ms;
}

// The point `distance` tiles along the lane, from the berth.
Position along(const ShipEnd& end, float distance) {
    Position here = end.lane.front();
    for (std::size_t i = 1; i < end.lane.size(); ++i) {
        const Position& next = end.lane[i];
        const float step = tile_distance(here, next);
        if (distance <= step) {
            const float part = step > 0.0f ? distance / step : 0.0f;
            here.x += (next.x - here.x) * part;
            here.y += (next.y - here.y) * part;
            return here;
        }
        distance -= step;
        here = next;
    }
    return here;
}

Facing side_of(float dx) { return dx < 0.0f ? Facing::west : Facing::east; }

}  // namespace

const ShipRoute* ShipLines::find(std::uint32_t route_id) const {
    const auto it = std::find_if(routes.begin(), routes.end(), [&](const ShipRoute& r) { return r.id == route_id; });
    return it == routes.end() ? nullptr : &*it;
}

std::uint64_t crossing_ms(const ShipLines& lines, const ShipRoute& route) {
    return static_cast<std::uint64_t>((route.ends[0].length + route.ends[1].length) / lines.speed * 1000.0f);
}

std::uint64_t next_departure_ms(const ShipLines& lines, const ShipRoute& route, std::uint64_t now_ms) {
    return lines.every_ms - route_clock(lines, route, now_ms) % lines.every_ms;
}

ShipState ship_at(const ShipLines& lines, const ShipRoute& route, int ship, std::uint64_t now_ms) {
    const auto clock = route_clock(lines, route, now_ms);
    ShipState state;
    state.voyage = clock / lines.every_ms;
    state.from = static_cast<int>((state.voyage + static_cast<std::uint64_t>(ship)) % 2);
    state.to = 1 - state.from;
    const ShipEnd& out = route.ends[state.from];
    const ShipEnd& in = route.ends[state.to];
    const float sailed = static_cast<float>(clock % lines.every_ms) / 1000.0f * lines.speed;
    if (sailed < out.length) {
        state.position = along(out, sailed);
        state.position.facing = side_of(out.lane.back().x - out.lane.front().x);
        return state;
    }
    state.out_at_sea = true;
    const float left = in.length - (sailed - out.length);
    state.moored = left <= 0.0f;
    state.position = along(in, std::max(0.0f, left));
    // Moored, it already looks to where it will leave.
    const float inwards = in.lane.front().x - in.lane.back().x;
    state.position.facing = side_of(state.moored ? -inwards : inwards);
    return state;
}

std::optional<ShipLines> parse_ship_lines(const nlohmann::json& ships, std::string& error) {
    try {
        ShipLines lines;
        lines.every_ms = ships.at("every_s").get<std::uint64_t>() * 1000;
        lines.stagger_ms = ships.at("stagger_s").get<std::uint64_t>() * 1000;
        lines.speed = ships.at("speed_tiles_per_s").get<float>();
        lines.board_radius = ships.at("board_radius").get<float>();
        lines.ship_entry = ships.at("ship_entry").get<std::uint32_t>();
        if (lines.every_ms == 0 || lines.speed <= 0.0f) {
            error = "ships.json: every_s y speed_tiles_per_s deben ser positivos";
            return std::nullopt;
        }
        for (const auto& row : ships.at("routes")) {
            ShipRoute route;
            route.id = row.at("id").get<std::uint32_t>();
            const auto name = "ships.json, ruta " + std::to_string(route.id) + ": ";
            const auto& ends = row.at("ends");
            if (ends.size() != route.ends.size() || lines.find(route.id)) {
                error = name + "hacen falta dos puertos y un id que no se repita";
                return std::nullopt;
            }
            for (std::size_t i = 0; i < route.ends.size(); ++i) {
                ShipEnd& end = route.ends[i];
                end.port = ends[i].at("port").get<std::string>();
                end.jetty = ends[i].at("jetty").get<int>();
                for (const auto& point : ends[i].at("lane")) {
                    Position p;
                    p.x = point.at(0).get<float>();
                    p.y = point.at(1).get<float>();
                    if (!end.lane.empty()) end.length += tile_distance(end.lane.back(), p);
                    end.lane.push_back(p);
                }
                if (end.lane.size() < 2) {
                    error = name + "el recorrido de " + end.port + " necesita dos puntos";
                    return std::nullopt;
                }
            }
            if (crossing_ms(lines, route) + 10000 > lines.every_ms) {
                error = name + "el barco no espera ni diez segundos en el muelle";
                return std::nullopt;
            }
            lines.routes.push_back(std::move(route));
        }
        return lines;
    } catch (const std::exception& e) {
        error = std::string("ships.json: ") + e.what();
        return std::nullopt;
    }
}

}  // namespace tf::zones
