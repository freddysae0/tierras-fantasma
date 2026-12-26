// The ships of ship_lines.hpp in the world: the creature that is seen, the
// passages that the captains give and the passengers on board (R26-R27).
#pragma once

#include "game/core/entity.hpp"
#include "game/systems/s17_zones/ship_lines.hpp"

#include "common/opcodes.hpp"

#include <cstdint>
#include <optional>
#include <set>
#include <vector>

namespace tf {
class World;
class Session;
struct Packet;
struct PointOfInterest;
}  // namespace tf

namespace tf::zones {

class Zones;

// A place in the next ship. It is lost if the character is not at the jetty in time.
struct Passage {
    std::uint32_t route_id = 0;
    int from = 0;                  // end of the route
    std::uint64_t departs_at_ms = 0;
    int ship = 0;                  // which of the two, once it sails
    std::uint64_t voyage = 0;
    bool sailing = false;
    bool crossed = false;          // already in front of the other port
};

class Ships {
public:
    Ships(World& world, Zones& zones, ShipLines lines) : world_(world), zones_(zones), lines_(std::move(lines)) {}

    const ShipLines& lines() const { return lines_; }
    // The routes whose two ports exist in this world.
    const std::vector<const ShipRoute*>& routes() const;
    // The end of the route that is that port, or -1.
    static int end_at(const ShipRoute& route, const std::string& port);

    void handle_routes(Session& session, Packet& packet);
    void handle_board(Session& session, Packet& packet);
    void send_routes(Player& player, const Creature& captain);

    // Whoever leaves the game on board comes back at the port it was going to.
    void on_leaving_world(Player& player, Passage& passage);

    void update();

private:
    void move_ships();
    void advance(Player& player, Passage& passage);
    void depart(Player& player, Passage& passage, const ShipRoute& route);
    void drop(Player& player);
    std::optional<Position> jetty(const ShipEnd& end) const;
    // Where a passenger stands on the deck.
    static Position on_deck(const Player& player, const Position& ship);
    std::optional<PointOfInterest> port_of(const Creature& captain) const;
    void send_result(const Player& player, ShipResult result, std::uint32_t route_id, std::uint64_t ms);

    World& world_;
    Zones& zones_;
    ShipLines lines_;
    mutable std::optional<std::vector<const ShipRoute*>> routes_;  // on first use: the terrain (22) installs later
    std::vector<ObjectGuid> hulls_;                                // the creature of each ship, by route and ship
    std::set<ObjectGuid> passengers_;                              // with a passage, waiting or sailing
};

}  // namespace tf::zones
