// System 17 · world, zones and travel (docs/sistemas/17-mundo-zonas-y-viaje.md).
//
//   zones     zone_at (22's region -> zone, or data rectangles), rest areas,
//             PvP rules (decision B7), zone changes and exploration.
//   hearth    the insignia de hogar: bind at an innkeeper, 10 s cast, cooldown.
//   teleport  server-side relocation through IVisibility::relocate + SMSG_TELEPORT.
//   taxi      casas de postas: routes between known post houses, paid with
//             IMoney, travelled by the server segment by segment.
//   ships     between continents, by timetable (ships.hpp).
//
// Like WoW's AreaTable + Player::UpdateZone/CheckAreaExploreAndOutdoor +
// the hearthstone spell + the flight master (TaxiNodes, TaxiPath).
#pragma once

#include "game/core/contracts/s17_zones.hpp"
#include "game/core/entity.hpp"
#include "game/core/game_events.hpp"
#include "game/systems/s17_zones/ships.hpp"
#include "game/systems/s17_zones/taxi_network.hpp"
#include "game/systems/s17_zones/zone_data.hpp"

#include "common/opcodes.hpp"

#include <chrono>
#include <cstdint>
#include <map>
#include <optional>
#include <set>
#include <unordered_map>
#include <vector>

namespace tf {
class World;
class Session;
struct Packet;
}  // namespace tf

namespace tf::zones {

struct BindPoint {
    Position position;
    std::uint32_t zone_id = 0;
};

// What 17 keeps per character (component). Saved by the CharacterPart.
struct ZoneState : Component {
    std::uint32_t zone_id = 0;                 // last zone the client was told about
    std::set<std::uint32_t> discovered;        // explored regions
    std::set<std::uint32_t> taxi_nodes;        // known post houses
    std::set<std::uint32_t> places;            // named places it has been to (poi_id)
    std::optional<BindPoint> bind;             // nullopt = start location of the race (R17)
    std::int64_t hearth_ready_at = 0;          // unix seconds; runs while offline (R19)

    // Runtime only (not saved).
    std::uint32_t place_id = 0;                // the named place it is in now
    std::uint64_t hearth_cast_end_ms = 0;      // 0 = not casting
    struct Trip {
        std::vector<Position> path;            // waypoints; path[0] is where it started
        std::size_t next = 1;                  // index of the waypoint it is heading to
        std::uint32_t dest_node = 0;
        std::uint32_t price = 0;
        float length = 0.0f;
    };
    std::optional<Trip> trip;
    std::optional<Passage> passage;            // of a ship: waiting for it, or on board
};

class Zones final : public IZones {
public:
    Zones(World& world, ZoneData data);

    // --- IZones ---
    const ZoneInfo* zone_at(const Position& position) const override;
    bool is_rest_area(const Position& position) const override;
    bool pvp_allowed(const Player& attacker, const Player& victim) const override;
    bool teleport(Player& player, const Position& destination) override;
    bool region_discovered(const Player& player, std::uint32_t region_id) const override;
    void map_region_to_zone(std::uint32_t region_id, std::uint32_t zone_id) override;
    void add_static_zone(const ZoneInfo& zone) override { static_zones_[zone.zone_id] = zone; }
    bool is_traveling(const Player& player) const override;
    void use_hearthstone(Player& player) override;

    // --- helpers (also used by the tests) ---
    const ZoneData& data() const { return data_; }
    // Exploration unit at a position: 22's region, or the zone while 22 gives none.
    std::uint32_t region_at(const Position& position) const;
    BindPoint bind_point(const Player& player) const;
    const TaxiNetwork& taxi(std::uint32_t map_id) const;
    std::vector<PointOfInterest> pois(std::uint32_t map_id) const;
    std::int64_t now_s() const;  // unix seconds on the world clock
    bool teleport(Player& player, const Position& destination, TeleportCause cause);
    // Binds the insignia at an innkeeper's position (R16) and tells the client.
    void bind_at(Player& player, const Creature& innkeeper);

    // --- events ---
    void on_moved(const EntityMoved& event);
    void on_entered_world(const PlayerEnteredWorld& event);
    void on_leaving_world(const PlayerLeavingWorld& event);
    void on_damage(const DamageDealt& event);
    void on_entered_combat(const EnteredCombat& event);
    void on_gossip(const GossipOptionSelected& event);

    // --- opcodes ---
    void handle_binder_activate(Session& session, Packet& packet);
    void handle_use_hearthstone(Session& session, Packet& packet);
    void handle_taxi_nodes(Session& session, Packet& packet);
    void handle_activate_taxi(Session& session, Packet& packet);

    void update(std::chrono::milliseconds elapsed);

    Ships& ships() { return ships_; }
    // Moves the entity through IVisibility::relocate and makes sure EntityMoved is published once.
    void move_server_side(Player& player, const Position& to);
    bool can_act(const Player& player) const;  // alive and not in combat

private:
    void refresh_location(Player& player, bool force_send);
    void discover_region(Player& player, ZoneState& state, std::uint32_t region_id, const ZoneInfo* zone);
    // Named places: PlaceEntered, and SMSG_MAP_PLACES with the ones it knows.
    void refresh_place(Player& player, ZoneState& state);
    void send_places(Player& player, const std::vector<PointOfInterest>& places);
    std::vector<PointOfInterest> known_places(const ZoneState& state) const;
    // Every point with a name of the continent, by poi_id (built on first use).
    const std::map<std::uint32_t, PointOfInterest>& named_places() const;
    void interrupt_hearth(Player& player);
    void finish_hearth(Player& player, ZoneState& state);
    void advance_trip(Player& player, ZoneState& state, float budget);
    void end_trip(Player& player, ZoneState& state);
    void send_taxi_nodes(Player& player, const TaxiNode& current);
    void send_hearth_result(const Player& player, HearthstoneResult result, std::uint32_t seconds);
    void send_taxi_result(const Player& player, TaxiResult result, std::uint32_t dest, std::uint32_t duration_s);
    const ZoneInfo* zone_of_region(std::uint32_t map_id, std::uint32_t region_id) const;
    bool node_usable(const Player& player, const ZoneState& state, const TaxiNode& node) const;

    World& world_;
    ZoneData data_;
    Ships ships_;
    std::int64_t start_unix_ = 0;
    std::unordered_map<std::uint32_t, std::uint32_t> region_overrides_;           // map_region_to_zone
    std::unordered_map<std::uint32_t, ZoneInfo> static_zones_;                    // of the dungeon copies (25)
    mutable std::unordered_map<std::uint64_t, std::uint32_t> derived_regions_;    // (map, region) -> zone (0 = none)
    mutable std::map<std::uint32_t, TaxiNetwork> networks_;                       // per map, built on first use
    mutable std::optional<std::map<std::uint32_t, PointOfInterest>> named_places_;
    std::set<ObjectGuid> busy_;                                                   // casting or travelling
    ObjectGuid relocating_;          // set while move_server_side calls relocate
    bool relocate_published_ = false;
};

}  // namespace tf::zones
