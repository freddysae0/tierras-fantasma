// System 17 · Mundo, zonas y viaje (docs/sistemas/17-mundo-zonas-y-viaje.md).
//
// install(): loads server/data/s17_zones/ (bad data aborts startup), provides
// IZones, listens to movement, combat and gossip events, registers the
// opcodes and the CharacterPart (character_zone, character_homebind,
// character_taxi_node, character_place and the rows it adds to 04's character_exploration).
#include "common/db/database.hpp"
#include "common/log.hpp"
#include "common/session.hpp"
#include "game/core/system.hpp"
#include "game/systems/s17_zones/zones.hpp"
#include "game/world.hpp"

#include <memory>

namespace tf::systems {

namespace {

using zones::BindPoint;
using zones::ZoneState;

// What the CharacterPart reads and writes (plain data: crosses threads).
struct SavedZones {
    std::uint32_t zone_id = 0;
    std::set<std::uint32_t> discovered;
    std::set<std::uint32_t> taxi_nodes;
    std::set<std::uint32_t> places;
    std::optional<BindPoint> bind;
    std::int64_t hearth_ready_at = 0;
};

CharacterPart zones_part() {
    CharacterPart part;
    part.name = "s17_zones";
    part.load = [](db::Database& db, ObjectGuid guid) -> CharacterPart::Apply {
        const auto id = static_cast<std::int64_t>(guid.counter());
        SavedZones loaded;
        auto zone = db.prepare("SELECT zone_id FROM character_zone WHERE guid = ?1");
        zone.bind(1, id);
        if (zone.step()) loaded.zone_id = static_cast<std::uint32_t>(zone.column_int(0));
        auto regions = db.prepare("SELECT region_id FROM character_exploration WHERE guid = ?1");
        regions.bind(1, id);
        while (regions.step()) loaded.discovered.insert(static_cast<std::uint32_t>(regions.column_int(0)));
        auto nodes = db.prepare("SELECT node_id FROM character_taxi_node WHERE guid = ?1");
        nodes.bind(1, id);
        while (nodes.step()) loaded.taxi_nodes.insert(static_cast<std::uint32_t>(nodes.column_int(0)));
        auto places = db.prepare("SELECT poi_id FROM character_place WHERE guid = ?1");
        places.bind(1, id);
        while (places.step()) loaded.places.insert(static_cast<std::uint32_t>(places.column_int(0)));
        auto bind = db.prepare(
            "SELECT bound, map_id, position_x, position_y, zone_id, hearth_ready_at FROM character_homebind WHERE guid = ?1");
        bind.bind(1, id);
        if (bind.step()) {
            if (bind.column_int(0) != 0) {
                BindPoint point;
                point.position.map_id = static_cast<std::uint32_t>(bind.column_int(1));
                point.position.x = static_cast<float>(bind.column_double(2));
                point.position.y = static_cast<float>(bind.column_double(3));
                point.zone_id = static_cast<std::uint32_t>(bind.column_int(4));
                loaded.bind = point;
            }
            loaded.hearth_ready_at = bind.column_int(5);
        }
        return [loaded](Player& player) {
            auto& state = player.get_or_add<ZoneState>();
            state.zone_id = loaded.zone_id;
            state.discovered = loaded.discovered;
            state.taxi_nodes = loaded.taxi_nodes;
            state.places = loaded.places;
            state.bind = loaded.bind;
            state.hearth_ready_at = loaded.hearth_ready_at;
        };
    };
    part.snapshot = [](const Player& player) -> CharacterPart::Write {
        SavedZones copy;
        if (const auto* state = player.get<ZoneState>()) {
            copy = {state->zone_id, state->discovered, state->taxi_nodes, state->places, state->bind, state->hearth_ready_at};
        }
        const auto id = static_cast<std::int64_t>(player.guid().counter());
        const auto now = db::unix_now();
        return [copy, id, now](db::Database& db) {
            db.prepare("INSERT OR REPLACE INTO character_zone (guid, zone_id) VALUES (?1, ?2)")
                .bind(1, id)
                .bind(2, copy.zone_id)
                .run();
            const BindPoint bind = copy.bind.value_or(BindPoint{});
            db.prepare(
                  "INSERT OR REPLACE INTO character_homebind (guid, bound, map_id, position_x, position_y, zone_id,"
                  " hearth_ready_at) VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7)")
                .bind(1, id)
                .bind(2, copy.bind ? 1 : 0)
                .bind(3, bind.position.map_id)
                .bind(4, static_cast<double>(bind.position.x))
                .bind(5, static_cast<double>(bind.position.y))
                .bind(6, bind.zone_id)
                .bind(7, copy.hearth_ready_at)
                .run();
            // Only adds rows: 04 writes the same table (INSERT OR IGNORE too).
            auto region = db.prepare(
                "INSERT OR IGNORE INTO character_exploration (guid, region_id, discovered_at) VALUES (?1, ?2, ?3)");
            for (const auto id_region : copy.discovered) {
                region.bind(1, id).bind(2, id_region).bind(3, now);
                region.run();
                region.reset();
            }
            auto node = db.prepare("INSERT OR IGNORE INTO character_taxi_node (guid, node_id, discovered_at) VALUES (?1, ?2, ?3)");
            for (const auto node_id : copy.taxi_nodes) {
                node.bind(1, id).bind(2, node_id).bind(3, now);
                node.run();
                node.reset();
            }
            auto place = db.prepare("INSERT OR IGNORE INTO character_place (guid, poi_id, discovered_at) VALUES (?1, ?2, ?3)");
            for (const auto poi_id : copy.places) {
                place.bind(1, id).bind(2, poi_id).bind(3, now);
                place.run();
                place.reset();
            }
        };
    };
    part.erase = [](db::Database& db, ObjectGuid guid) {
        const auto id = static_cast<std::int64_t>(guid.counter());
        db.prepare("DELETE FROM character_zone WHERE guid = ?1").bind(1, id).run();
        db.prepare("DELETE FROM character_homebind WHERE guid = ?1").bind(1, id).run();
        db.prepare("DELETE FROM character_taxi_node WHERE guid = ?1").bind(1, id).run();
        db.prepare("DELETE FROM character_place WHERE guid = ?1").bind(1, id).run();
    };
    return part;
}

class ZonesSystem final : public System {
public:
    std::string_view name() const override { return "s17_zones"; }

    bool install(World& world) override {
        auto zones_json = world.content().load("s17_zones/zones.json");
        auto travel_json = world.content().load("s17_zones/travel.json");
        auto ships_json = world.content().load("s17_zones/ships.json");
        if (!zones_json || !travel_json || !ships_json) {
            log::error("zones.data_missing", {});
            return false;
        }
        std::string error;
        auto data = zones::parse_zone_data(*zones_json, *travel_json, error);
        if (!data) {
            log::error("zones.data_invalid", {{"error", error}});
            return false;
        }
        auto ships = zones::parse_ship_lines(*ships_json, error);
        if (!ships) {
            log::error("zones.data_invalid", {{"error", error}});
            return false;
        }
        data->ships = std::move(*ships);
        zones_ = std::make_shared<zones::Zones>(world, std::move(*data));
        world.services().provide<IZones>(zones_);
        world.characters().add_part(zones_part());

        auto z = zones_;
        auto& events = world.events();
        events.subscribe<EntityMoved>([z](const EntityMoved& e) { z->on_moved(e); });
        events.subscribe<PlayerEnteredWorld>([z](const PlayerEnteredWorld& e) { z->on_entered_world(e); });
        events.subscribe<PlayerLeavingWorld>([z](const PlayerLeavingWorld& e) { z->on_leaving_world(e); });
        events.subscribe<DamageDealt>([z](const DamageDealt& e) { z->on_damage(e); });
        events.subscribe<EnteredCombat>([z](const EnteredCombat& e) { z->on_entered_combat(e); });
        events.subscribe<GossipOptionSelected>([z](const GossipOptionSelected& e) { z->on_gossip(e); });

        auto& opcodes = world.opcodes();
        opcodes.add(Opcode::CMSG_BINDER_ACTIVATE, SessionState::in_world,
                    [z](Session& s, Packet& p) { z->handle_binder_activate(s, p); });
        opcodes.add(Opcode::CMSG_USE_HEARTHSTONE, SessionState::in_world,
                    [z](Session& s, Packet& p) { z->handle_use_hearthstone(s, p); });
        opcodes.add(Opcode::CMSG_TAXI_NODES, SessionState::in_world, [z](Session& s, Packet& p) { z->handle_taxi_nodes(s, p); });
        opcodes.add(Opcode::CMSG_ACTIVATE_TAXI, SessionState::in_world,
                    [z](Session& s, Packet& p) { z->handle_activate_taxi(s, p); });
        opcodes.add(Opcode::CMSG_SHIP_ROUTES, SessionState::in_world, [z](Session& s, Packet& p) { z->ships().handle_routes(s, p); });
        opcodes.add(Opcode::CMSG_SHIP_BOARD, SessionState::in_world, [z](Session& s, Packet& p) { z->ships().handle_board(s, p); });
        log::info("zones.loaded", {{"zones", zones_->data().zones.size()}});
        return true;
    }

    void update(World&, std::chrono::milliseconds elapsed) override { zones_->update(elapsed); }

private:
    std::shared_ptr<zones::Zones> zones_;
};

}  // namespace

std::unique_ptr<System> make_s17_zones() { return std::make_unique<ZonesSystem>(); }

}  // namespace tf::systems
