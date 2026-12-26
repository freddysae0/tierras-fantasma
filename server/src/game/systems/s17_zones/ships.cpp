#include "game/systems/s17_zones/ships.hpp"

#include "common/log.hpp"
#include "common/metrics.hpp"
#include "common/packet.hpp"
#include "common/session.hpp"
#include "game/core/contracts/s08_creatures.hpp"
#include "game/core/contracts/s21_visibility.hpp"
#include "game/core/contracts/s22_terrain.hpp"
#include "game/systems/s17_zones/zones.hpp"
#include "game/world.hpp"

#include <cmath>
#include <string>

namespace tf::zones {

const std::vector<const ShipRoute*>& Ships::routes() const {
    if (!routes_) {
        routes_.emplace();
        for (const auto& route : lines_.routes) {
            if (jetty(route.ends[0]) && jetty(route.ends[1])) routes_->push_back(&route);
        }
    }
    return *routes_;
}

int Ships::end_at(const ShipRoute& route, const std::string& port) {
    for (int i = 0; i < 2; ++i) {
        if (route.ends[i].port == port) return i;
    }
    return -1;
}

std::optional<Position> Ships::jetty(const ShipEnd& end) const {
    const auto* terrain = world_.services().get<ITerrain>();
    return terrain ? terrain->mark(end.port, "pier_" + std::to_string(end.jetty)) : std::nullopt;
}

Position Ships::on_deck(const Player& player, const Position& ship) {
    Position p = ship;
    p.x += static_cast<float>(player.guid().counter() % 5) * 0.8f - 1.6f;  // side by side, not one inside another
    p.y += 0.2f;                                                           // drawn in front of the ship
    return p;
}

std::optional<PointOfInterest> Ships::port_of(const Creature& captain) const {
    const auto* terrain = world_.services().get<ITerrain>();
    if (!terrain) return std::nullopt;
    auto place = terrain->place_at(captain.position.map_id, captain.position.x, captain.position.y);
    return place && place->kind == PoiKind::port ? place : std::nullopt;
}

// ------------------------------------------------------------ captains ---

void Ships::handle_routes(Session& session, Packet& packet) {
    Player* player = world_.player_of(session);
    const auto npc_guid = packet.payload.read_u64();
    if (!player || !npc_guid) return;
    const Creature* npc = world_.find_creature(ObjectGuid{*npc_guid});
    const auto* creatures = world_.services().get<ICreatures>();
    if (!npc || !creatures || !creatures->can_interact(*player, *npc, NpcFlag::ship_captain)) {
        metrics().increment("ship_hello_rejected_total");
        return;
    }
    send_routes(*player, *npc);
}

void Ships::send_routes(Player& player, const Creature& captain) {
    const auto port = port_of(captain);
    const auto* terrain = world_.services().get<ITerrain>();
    if (!port || !terrain) return;
    struct Row {
        const ShipRoute* route;
        PointOfInterest to;
    };
    std::vector<Row> rows;
    for (const ShipRoute* route : routes()) {
        const int from = end_at(*route, port->key);
        if (from < 0) continue;
        if (const auto to = terrain->place(route->ends[1 - from].port)) rows.push_back({route, *to});
    }
    ByteBuffer b;
    b.write_u8(static_cast<std::uint8_t>(rows.size()));
    for (const auto& [route, to] : rows) {
        Position there;
        there.map_id = to.map_id;
        there.x = to.x;
        there.y = to.y;
        const ZoneInfo* zone = zones_.zone_at(there);
        b.write_u32(route->id);
        b.write_string(to.name);
        b.write_string(zone ? zone->name : std::string());
        b.write_u8(zone ? zone->min_level : 0);
        b.write_u8(zone ? zone->max_level : 0);
        b.write_u32(static_cast<std::uint32_t>(next_departure_ms(lines_, *route, world_.now_ms()) / 1000));
        b.write_u32(static_cast<std::uint32_t>(crossing_ms(lines_, *route) / 1000));
    }
    world_.send_to(player, {Opcode::SMSG_SHIP_ROUTES, std::move(b)});
}

void Ships::send_result(const Player& player, ShipResult result, std::uint32_t route_id, std::uint64_t ms) {
    ByteBuffer b;
    b.write_u8(static_cast<std::uint8_t>(result));
    b.write_u32(route_id);
    b.write_u32(static_cast<std::uint32_t>((ms + 999) / 1000));
    world_.send_to(player, {Opcode::SMSG_SHIP_RESULT, std::move(b)});
}

void Ships::handle_board(Session& session, Packet& packet) {
    Player* player = world_.player_of(session);
    const auto npc_guid = packet.payload.read_u64();
    const auto route_id = packet.payload.read_u32();
    if (!player || !npc_guid || !route_id) return;
    auto reject = [&](ShipResult result) {
        metrics().increment("ship_rejected_total");
        send_result(*player, result, *route_id, 0);
    };
    const Creature* npc = world_.find_creature(ObjectGuid{*npc_guid});
    const auto* creatures = world_.services().get<ICreatures>();
    if (!npc || !creatures || !creatures->has_npc_flag(*npc, NpcFlag::ship_captain)) return reject(ShipResult::SHIP_NOT_A_CAPTAIN);
    if (!creatures->can_interact(*player, *npc, NpcFlag::ship_captain)) return reject(ShipResult::SHIP_TOO_FAR);
    if (zones_.is_traveling(*player) || !zones_.can_act(*player)) return reject(ShipResult::SHIP_NOT_ALLOWED);
    const auto port = port_of(*npc);
    const ShipRoute* route = nullptr;
    for (const ShipRoute* r : routes()) {
        if (r->id == *route_id && port && end_at(*r, port->key) >= 0) route = r;
    }
    if (!route) return reject(ShipResult::SHIP_UNKNOWN_ROUTE);

    Passage passage;
    passage.route_id = route->id;
    passage.from = end_at(*route, port->key);
    const auto wait = next_departure_ms(lines_, *route, world_.now_ms());
    passage.departs_at_ms = world_.now_ms() + wait;
    player->get_or_add<ZoneState>().passage = passage;  // another one, if it had it, is lost
    passengers_.insert(player->guid());
    metrics().increment("ship_passages_total");
    send_result(*player, ShipResult::SHIP_PASSAGE, route->id, wait);
}

// ------------------------------------------------------------- voyages ---

void Ships::update() {
    move_ships();
    const std::vector<ObjectGuid> passengers(passengers_.begin(), passengers_.end());
    for (const auto guid : passengers) {
        Player* player = world_.find_player(guid);
        auto* state = player ? player->get<ZoneState>() : nullptr;
        if (!state || !state->passage) {
            passengers_.erase(guid);
            continue;
        }
        advance(*player, *state->passage);
    }
}

void Ships::move_ships() {
    if (lines_.ship_entry == 0) return;
    auto* creatures = world_.services().get<ICreatures>();
    auto* visibility = world_.services().get<IVisibility>();
    if (!creatures) return;
    hulls_.resize(routes().size() * kShipsPerRoute);
    for (std::size_t i = 0; i < hulls_.size(); ++i) {
        const auto state = ship_at(lines_, *routes()[i / kShipsPerRoute], static_cast<int>(i % kShipsPerRoute), world_.now_ms());
        Creature* hull = world_.find_creature(hulls_[i]);
        if (!hull) {
            hull = creatures->spawn(lines_.ship_entry, state.position);
            hulls_[i] = hull ? hull->guid() : ObjectGuid{};
            continue;
        }
        const Position& at = hull->position;
        if (at.x == state.position.x && at.y == state.position.y && at.facing == state.position.facing) continue;
        if (visibility) visibility->relocate(*hull, state.position);
        else hull->position = state.position;
    }
}

void Ships::advance(Player& player, Passage& passage) {
    const ShipRoute& route = *lines_.find(passage.route_id);
    if (!passage.sailing) {
        if (world_.now_ms() >= passage.departs_at_ms) depart(player, passage, route);
        return;
    }
    const auto ship = ship_at(lines_, route, passage.ship, world_.now_ms());
    if (ship.moored || ship.voyage != passage.voyage) {
        const ShipEnd& end = route.ends[1 - passage.from];
        const Position there = jetty(end).value_or(player.position);
        drop(player);  // first: the port it arrives at is a discovery
        zones_.teleport(player, there, TeleportCause::TELEPORT_SHIP_ARRIVAL);  // the client takes control again
        log::info("travel.arrived", {{"kind", "ship"}, {"route", route.id}, {"port", end.port}});
        return;
    }
    if (ship.out_at_sea && !passage.crossed) {
        passage.crossed = true;
        zones_.teleport(player, on_deck(player, ship.position), TeleportCause::TELEPORT_SHIP_CROSSING);
        return;
    }
    zones_.move_server_side(player, on_deck(player, ship.position));
}

void Ships::depart(Player& player, Passage& passage, const ShipRoute& route) {
    const auto pier = jetty(route.ends[passage.from]);
    const bool here = pier && tile_distance(player.position, *pier) <= lines_.board_radius;
    if (!here || !zones_.can_act(player) || zones_.is_traveling(player)) {
        metrics().increment("ship_missed_total");
        const auto route_id = route.id;
        drop(player);
        send_result(player, ShipResult::SHIP_MISSED, route_id, 0);
        return;
    }
    for (int ship = 0; ship < kShipsPerRoute; ++ship) {
        const auto state = ship_at(lines_, route, ship, world_.now_ms());
        if (state.from != passage.from) continue;
        passage.ship = ship;
        passage.voyage = state.voyage;
        passage.sailing = true;
        send_result(player, ShipResult::SHIP_DEPARTED, route.id, crossing_ms(lines_, route));
        zones_.move_server_side(player, on_deck(player, state.position));
    }
    metrics().increment("travel_trips_total");
    log::info("travel.started", {{"kind", "ship"}, {"route", route.id}, {"port", route.ends[passage.from].port}});
}

void Ships::drop(Player& player) {
    player.get_or_add<ZoneState>().passage.reset();
    passengers_.erase(player.guid());
}

void Ships::on_leaving_world(Player& player, Passage& passage) {
    if (passage.sailing) {
        const ShipRoute& route = *lines_.find(passage.route_id);
        player.position = jetty(route.ends[1 - passage.from]).value_or(player.position);
    }
    drop(player);
}

}  // namespace tf::zones
