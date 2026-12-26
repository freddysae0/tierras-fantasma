#include "game/systems/s17_zones/zones.hpp"

#include "common/db/database.hpp"
#include "common/log.hpp"
#include "common/metrics.hpp"
#include "common/packet.hpp"
#include "common/session.hpp"
#include "game/core/contracts/s05_combat.hpp"
#include "game/core/contracts/s07_death.hpp"
#include "game/core/contracts/s08_creatures.hpp"
#include "game/core/contracts/s11_money.hpp"
#include "game/core/contracts/s21_visibility.hpp"
#include "game/core/contracts/s25_dungeons.hpp"
#include "game/world.hpp"

#include <algorithm>
#include <cmath>

namespace tf::zones {

namespace {

std::uint64_t region_key(std::uint32_t map_id, std::uint32_t region_id) {
    return (static_cast<std::uint64_t>(map_id) << 32) | region_id;
}

Position at(std::uint32_t map_id, float x, float y) {
    Position p;
    p.map_id = map_id;
    p.x = x;
    p.y = y;
    return p;
}

// Faces the direction of travel (dominant axis), like a walking character.
Facing facing_towards(const Position& from, const Position& to) {
    const float dx = to.x - from.x;
    const float dy = to.y - from.y;
    if (std::abs(dx) >= std::abs(dy)) return dx >= 0 ? Facing::east : Facing::west;
    return dy >= 0 ? Facing::south : Facing::north;
}

bool is_contested(const ZoneInfo& zone) { return zone.owner == Faction::none && !zone.sanctuary; }

}  // namespace

Zones::Zones(World& world, ZoneData data) : world_(world), data_(std::move(data)), ships_(world, *this, data_.ships), start_unix_(db::unix_now()) {}

std::int64_t Zones::now_s() const { return start_unix_ + static_cast<std::int64_t>(world_.now_ms() / 1000); }

// --------------------------------------------------------------- zones ---

std::vector<PointOfInterest> Zones::pois(std::uint32_t map_id) const {
    std::vector<PointOfInterest> result;
    if (const auto* terrain = world_.services().get<ITerrain>()) {
        for (PoiKind kind : {PoiKind::start_location, PoiKind::capital, PoiKind::breach, PoiKind::town, PoiKind::camp,
                             PoiKind::port}) {
            auto some = terrain->points_of_interest(map_id, kind);
            result.insert(result.end(), some.begin(), some.end());
        }
    }
    if (result.empty()) {  // 22 gives no places yet: the ones in the data
        for (const auto& poi : data_.fallback_pois) {
            if (poi.map_id == map_id) result.push_back(poi);
        }
    }
    return result;
}

void Zones::map_region_to_zone(std::uint32_t region_id, std::uint32_t zone_id) {
    region_overrides_[region_id] = zone_id;
}

const ZoneInfo* Zones::zone_of_region(std::uint32_t map_id, std::uint32_t region_id) const {
    auto zone_by_id = [&](std::uint32_t id) -> const ZoneInfo* {
        const ZoneDef* def = data_.find(id);
        return def ? &def->info : nullptr;
    };
    if (auto it = region_overrides_.find(region_id); it != region_overrides_.end()) return zone_by_id(it->second);
    if (auto it = data_.region_zones.find(region_id); it != data_.region_zones.end()) return zone_by_id(it->second);

    const auto key = region_key(map_id, region_id);
    if (auto it = derived_regions_.find(key); it != derived_regions_.end()) return zone_by_id(it->second);

    // Derive it once from 22: the capital or start location in the region
    // decides the zone; otherwise the region's faction does.
    const auto* terrain = world_.services().get<ITerrain>();
    const auto region = terrain ? terrain->region(map_id, region_id) : std::nullopt;
    if (!region) return nullptr;  // unknown region: the caller falls back to rectangles
    // The designed world says it; in any other, the points and the owner do.
    const ZoneDef* zone = data_.find(region->zone_id);
    for (const auto& poi : pois(map_id)) {
        if (zone) break;
        if (poi.region_id != region_id) continue;
        if (poi.kind == PoiKind::capital) zone = data_.for_kind(ZoneKind::capital, poi.race_id, poi.faction);
        if (!zone && poi.kind == PoiKind::start_location) zone = data_.for_kind(ZoneKind::starter, poi.race_id, poi.faction);
    }
    if (!zone) {
        zone = region->faction == Faction::none ? data_.for_kind(ZoneKind::contested, 0, Faction::none)
                                                : data_.for_kind(ZoneKind::leveled, 0, region->faction);
    }
    derived_regions_[key] = zone ? zone->info.zone_id : 0;
    return zone ? &zone->info : nullptr;
}

const ZoneInfo* Zones::zone_at(const Position& position) const {
    if (const auto* terrain = world_.services().get<ITerrain>()) {
        if (const StaticMap* map = terrain->static_map(position.map_id)) {  // a dungeon is one zone
            if (auto it = static_zones_.find(map->zone_id); it != static_zones_.end()) return &it->second;
            const ZoneDef* def = data_.find(map->zone_id);
            return def ? &def->info : nullptr;
        }
        // A whole city is one zone, even if it reaches the next region.
        const auto place = terrain->place_at(position.map_id, position.x, position.y);
        const auto region = place && place->region_id != 0 ? place->region_id
                                                           : terrain->at(position.map_id, position.x, position.y).region_id;
        if (region != 0) {
            if (const ZoneInfo* zone = zone_of_region(position.map_id, region)) return zone;
        }
    }
    const ZoneDef* def = data_.at_rect(position);
    return def ? &def->info : nullptr;
}

std::uint32_t Zones::region_at(const Position& position) const {
    if (const auto* terrain = world_.services().get<ITerrain>()) {
        // Nothing to discover in a dungeon: its zone id is not a region.
        if (terrain->static_map(position.map_id)) return 0;
        const auto region = terrain->at(position.map_id, position.x, position.y).region_id;
        if (region != 0) return region;
    }
    const ZoneInfo* zone = zone_at(position);
    return zone ? zone->zone_id : 0;
}

bool Zones::is_rest_area(const Position& position) const {
    if (const auto* terrain = world_.services().get<ITerrain>()) {
        const auto place = terrain->place_at(position.map_id, position.x, position.y);
        if (place && place->kind == PoiKind::capital) return true;
        if (place && (place->kind == PoiKind::town || place->kind == PoiKind::start_location || place->kind == PoiKind::camp ||
                      place->kind == PoiKind::port)) {
            const auto inn = terrain->mark(place->key, "inn");
            if (inn && tile_distance(position, *inn) <= data_.rules.town_rest_radius) return true;
            if (place->kind != PoiKind::start_location) return false;  // a village also rests where players start
        }
    }
    for (const auto& poi : pois(position.map_id)) {
        float radius = 0.0f;
        if (poi.kind == PoiKind::capital) radius = data_.rules.capital_rest_radius;
        if (poi.kind == PoiKind::start_location) radius = data_.rules.start_rest_radius;
        if (radius > 0.0f && tile_distance(position, at(poi.map_id, poi.x, poi.y)) <= radius) return true;
    }
    return false;
}

// Decision B7: safe in your own territory; PvP always on in contested zones
// from level 10. Both must stand in a contested zone (no hitting from a
// sanctuary across the border).
bool Zones::pvp_allowed(const Player& attacker, const Player& victim) const {
    if (attacker.faction == victim.faction || attacker.faction == Faction::none || victim.faction == Faction::none) return false;
    if (is_traveling(attacker) || is_traveling(victim)) return false;  // nobody fights on a deck or in a carriage
    if (attacker.level < data_.rules.pvp_min_level || victim.level < data_.rules.pvp_min_level) return false;
    const ZoneInfo* a = zone_at(attacker.position);
    const ZoneInfo* v = zone_at(victim.position);
    return a && v && is_contested(*a) && is_contested(*v);
}

bool Zones::region_discovered(const Player& player, std::uint32_t region_id) const {
    const auto* state = player.get<ZoneState>();
    return state && state->discovered.contains(region_id);
}

bool Zones::is_traveling(const Player& player) const {
    const auto* state = player.get<ZoneState>();
    return state && (state->trip || (state->passage && state->passage->sailing));
}

void Zones::refresh_location(Player& player, bool force_send) {
    auto& state = player.get_or_add<ZoneState>();
    const ZoneInfo* zone = zone_at(player.position);
    const std::uint32_t zone_id = zone ? zone->zone_id : 0;
    if (zone_id != state.zone_id) {
        const auto old_zone = state.zone_id;
        state.zone_id = zone_id;
        world_.events().publish(ZoneChanged{player.guid(), old_zone, zone_id});
        metrics().increment("zone_changes_total");
        log::debug("zone.changed", {{"character_id", player.guid().counter()}, {"old_zone", old_zone}, {"new_zone", zone_id}});
        force_send = true;
    }
    if (force_send && zone) {
        ByteBuffer b;
        b.write_u32(zone->zone_id);
        b.write_string(zone->name);
        b.write_u8(zone->min_level);
        b.write_u8(zone->max_level);
        b.write_u8(static_cast<std::uint8_t>(zone->owner));
        b.write_u8(zone->sanctuary ? 1 : 0);
        b.write_u8(zone->rest_area ? 1 : 0);
        b.write_u8(is_contested(*zone) && player.level >= data_.rules.pvp_min_level ? 1 : 0);
        world_.send_to(player, {Opcode::SMSG_ZONE_CHANGED, std::move(b)});
    }
    if (!is_traveling(player)) {  // R24: no discoveries while the post house or a ship carries you
        const auto region = region_at(player.position);
        if (region != 0 && !state.discovered.contains(region)) discover_region(player, state, region, zone);
        refresh_place(player, state);
    }
}

// ------------------------------------------------------- named places ---

const std::map<std::uint32_t, PointOfInterest>& Zones::named_places() const {
    if (!named_places_) {
        named_places_.emplace();
        if (const auto* terrain = world_.services().get<ITerrain>()) {
            for (std::size_t kind = 1; kind < kPoiKindCount; ++kind) {
                for (auto& poi : terrain->points_of_interest(0, static_cast<PoiKind>(kind))) {
                    if (!poi.name.empty()) named_places_->emplace(poi.poi_id, std::move(poi));
                }
            }
        }
    }
    return *named_places_;
}

void Zones::refresh_place(Player& player, ZoneState& state) {
    const auto* terrain = world_.services().get<ITerrain>();
    if (!terrain) return;
    const Position& at_now = player.position;
    auto place = terrain->place_at(at_now.map_id, at_now.x, at_now.y, data_.rules.place_margin);
    if (!place && at_now.map_id == 0) {
        for (const auto& poi : terrain->points_of_interest(0, PoiKind::start_location)) {
            if (!poi.name.empty() && tile_distance(at_now, at(0, poi.x, poi.y)) <= data_.rules.start_place_radius) place = poi;
        }
    }
    const std::uint32_t id = place ? place->poi_id : 0;
    if (id == state.place_id) return;
    state.place_id = id;
    if (!place || place->key.empty()) return;
    const bool first = state.places.insert(id).second;
    if (first) {
        const auto guid = static_cast<std::int64_t>(player.guid().counter());
        const auto when = db::unix_now();
        world_.characters_db().post([guid, id, when](db::Database& db) {
            db.prepare("INSERT OR IGNORE INTO character_place (guid, poi_id, discovered_at) VALUES (?1, ?2, ?3)")
                .bind(1, guid)
                .bind(2, id)
                .bind(3, when)
                .run();
        });
        send_places(player, {*place});
        metrics().increment("places_discovered_total");
        log::debug("place.discovered", {{"character_id", player.guid().counter()}, {"place", place->key}});
    }
    world_.events().publish(PlaceEntered{player.guid(), place->key, id, first});
}

std::vector<PointOfInterest> Zones::known_places(const ZoneState& state) const {
    std::vector<PointOfInterest> out;
    for (const auto id : state.places) {
        const auto it = named_places().find(id);  // an id of another seed is not here
        if (it != named_places().end()) out.push_back(it->second);
    }
    return out;
}

void Zones::send_places(Player& player, const std::vector<PointOfInterest>& places) {
    constexpr std::size_t kPerPacket = 100;
    for (std::size_t from = 0; from < places.size(); from += kPerPacket) {
        const auto count = std::min(kPerPacket, places.size() - from);
        ByteBuffer b;
        b.write_u8(from + count < places.size() ? 1 : 0);  // more
        b.write_u8(static_cast<std::uint8_t>(count));
        for (std::size_t i = from; i < from + count; ++i) {
            const auto& place = places[i];
            // zone_of_region and not zone_at: the origin of a plan is inside it anyway.
            const ZoneInfo* zone = zone_of_region(place.map_id, place.region_id);
            b.write_u32(place.poi_id);
            b.write_u8(static_cast<std::uint8_t>(place.kind));
            b.write_u32(zone ? zone->zone_id : 0);
            b.write_string(place.name);
            b.write_f32(place.x);
            b.write_f32(place.y);
        }
        world_.send_to(player, {Opcode::SMSG_MAP_PLACES, std::move(b)});
    }
}

void Zones::discover_region(Player& player, ZoneState& state, std::uint32_t region_id, const ZoneInfo* zone) {
    state.discovered.insert(region_id);
    std::uint8_t level = zone ? static_cast<std::uint8_t>((zone->min_level + zone->max_level) / 2) : player.level;
    if (const auto* terrain = world_.services().get<ITerrain>()) {
        if (auto region = terrain->region(player.position.map_id, region_id)) level = region->level;
    }
    // Saved now (not only in the periodic save): a discovery is never lost.
    const auto guid = static_cast<std::int64_t>(player.guid().counter());
    const auto when = db::unix_now();
    world_.characters_db().post([guid, region_id, when](db::Database& db) {
        db.prepare("INSERT OR IGNORE INTO character_exploration (guid, region_id, discovered_at) VALUES (?1, ?2, ?3)")
            .bind(1, guid)
            .bind(2, region_id)
            .bind(3, when)
            .run();
    });
    ByteBuffer b;
    b.write_u32(region_id);
    b.write_u32(zone ? zone->zone_id : 0);
    b.write_string(zone ? zone->name : std::string());
    world_.send_to(player, {Opcode::SMSG_EXPLORATION, std::move(b)});
    metrics().increment("regions_discovered_total");
    world_.events().publish(RegionDiscovered{player.guid(), region_id, level});  // 04 gives the XP
}

// ------------------------------------------------------------ teleport ---

void Zones::move_server_side(Player& player, const Position& to) {
    const Position from = player.position;
    relocating_ = player.guid();
    relocate_published_ = false;
    if (auto* visibility = world_.services().get<IVisibility>()) {
        visibility->relocate(player, to);  // 21's relocate publishes EntityMoved itself
    } else {
        player.position = to;
    }
    const bool published = relocate_published_;
    relocating_ = {};
    if (!published) world_.events().publish(EntityMoved{player.guid(), from, player.position});
}

bool Zones::teleport(Player& player, const Position& destination) {
    return teleport(player, destination, TeleportCause::TELEPORT_SERVER);
}

bool Zones::teleport(Player& player, const Position& destination, TeleportCause cause) {
    move_server_side(player, destination);
    ByteBuffer b;
    b.write_u32(player.position.map_id);
    b.write_f32(player.position.x);
    b.write_f32(player.position.y);
    b.write_u8(facing_to_wire(player.position.facing));
    b.write_u8(static_cast<std::uint8_t>(cause));
    world_.send_to(player, {Opcode::SMSG_TELEPORT, std::move(b)});
    return true;
}

// ------------------------------------------------------------- events ---

void Zones::on_moved(const EntityMoved& event) {
    if (event.entity == relocating_) relocate_published_ = true;
    if (event.entity.type() != GuidType::player) return;
    Player* player = world_.find_player(event.entity);
    if (!player) return;
    auto& state = player->get_or_add<ZoneState>();
    const bool moved = tile_distance(event.from, event.to) > 0.01f;
    if (state.hearth_cast_end_ms != 0 && moved) interrupt_hearth(*player);  // R18
    refresh_location(*player, false);
}

void Zones::on_entered_world(const PlayerEnteredWorld& event) {
    Player* player = world_.find_player(event.player);
    if (!player) return;
    auto& state = player->get_or_add<ZoneState>();
    state.place_id = 0;
    send_places(*player, known_places(state));
    refresh_location(*player, true);
}

void Zones::on_leaving_world(const PlayerLeavingWorld& event) {
    Player* player = world_.find_player(event.player);
    if (!player) return;
    auto& state = player->get_or_add<ZoneState>();
    if (state.trip) {
        // R25: whoever leaves mid-trip comes back at the destination. Set
        // before 02 saves the position; no packets, the client is leaving.
        player->position = state.trip->path.back();
        state.trip.reset();
    }
    if (state.passage) ships_.on_leaving_world(*player, *state.passage);
    state.hearth_cast_end_ms = 0;
    busy_.erase(player->guid());
}

void Zones::on_damage(const DamageDealt& event) {
    if (event.amount == 0 || event.victim.type() != GuidType::player) return;
    if (Player* player = world_.find_player(event.victim)) interrupt_hearth(*player);
}

void Zones::on_entered_combat(const EnteredCombat& event) {
    if (event.entity.type() != GuidType::player) return;
    if (Player* player = world_.find_player(event.entity)) interrupt_hearth(*player);
}

// 08 already checked the NPC (R18 of 08) before publishing it.
void Zones::on_gossip(const GossipOptionSelected& event) {
    Player* player = world_.find_player(event.player);
    Creature* npc = world_.find_creature(event.npc);
    if (!player || !npc) return;
    const auto action = static_cast<GossipAction>(event.action);
    if (action == GossipAction::GOSSIP_ACTION_BIND_HOME) bind_at(*player, *npc);
    if (action == GossipAction::GOSSIP_ACTION_OPEN_FLIGHT_MASTER) {
        if (const TaxiNode* node = taxi(npc->position.map_id).nearest(npc->position, data_.rules.taxi_master_search_radius)) {
            send_taxi_nodes(*player, *node);
        }
    }
    if (action == GossipAction::GOSSIP_ACTION_OPEN_SHIPS) ships_.send_routes(*player, *npc);
}

// --------------------------------------------------------------- hearth ---

BindPoint Zones::bind_point(const Player& player) const {
    if (const auto* state = player.get<ZoneState>(); state && state->bind) return *state->bind;
    // R17: bound to the start location of the race until the first innkeeper.
    std::optional<Position> start;
    if (const auto* terrain = world_.services().get<ITerrain>()) {
        if (auto poi = terrain->start_location(player.race_id)) start = at(poi->map_id, poi->x, poi->y);
    }
    if (!start) {
        for (const auto& poi : data_.fallback_pois) {
            if (poi.kind == PoiKind::start_location && poi.race_id == player.race_id) start = at(poi.map_id, poi.x, poi.y);
        }
    }
    BindPoint bind;
    bind.position = start.value_or(player.position);
    const ZoneInfo* zone = zone_at(bind.position);
    bind.zone_id = zone ? zone->zone_id : 0;
    return bind;
}

void Zones::bind_at(Player& player, const Creature& innkeeper) {
    if (is_instance_map(innkeeper.position.map_id)) return;  // a dungeon copy is nobody's home: it closes
    auto& state = player.get_or_add<ZoneState>();
    BindPoint bind;
    bind.position = at(innkeeper.position.map_id, innkeeper.position.x, innkeeper.position.y);
    const ZoneInfo* zone = zone_at(bind.position);
    bind.zone_id = zone ? zone->zone_id : 0;
    state.bind = bind;
    metrics().increment("hearth_binds_total");
    ByteBuffer b;
    b.write_u32(bind.zone_id);
    b.write_string(zone ? zone->name : std::string());
    b.write_u32(bind.position.map_id);
    b.write_f32(bind.position.x);
    b.write_f32(bind.position.y);
    world_.send_to(player, {Opcode::SMSG_BIND_POINT, std::move(b)});
}

void Zones::send_hearth_result(const Player& player, HearthstoneResult result, std::uint32_t seconds) {
    ByteBuffer b;
    b.write_u8(static_cast<std::uint8_t>(result));
    b.write_u32(seconds);
    world_.send_to(player, {Opcode::SMSG_HEARTHSTONE_RESULT, std::move(b)});
}

bool Zones::can_act(const Player& player) const {
    if (const auto* death = world_.services().get<IDeath>(); death && death->is_dead(player)) return false;
    if (const auto* combat = world_.services().get<ICombat>(); combat && combat->in_combat(player)) return false;
    return true;
}

void Zones::handle_binder_activate(Session& session, Packet& packet) {
    Player* player = world_.player_of(session);
    const auto npc_guid = packet.payload.read_u64();
    if (!player || !npc_guid) return;
    Creature* npc = world_.find_creature(ObjectGuid{*npc_guid});
    const auto* creatures = world_.services().get<ICreatures>();
    // 08's rule: alive, same faction or neutral, close enough, innkeeper, not in combat.
    if (!npc || !creatures || !creatures->can_interact(*player, *npc, NpcFlag::innkeeper)) {
        metrics().increment("hearth_bind_rejected_total");
        return;
    }
    bind_at(*player, *npc);
}

void Zones::handle_use_hearthstone(Session& session, Packet&) {
    if (Player* player = world_.player_of(session)) use_hearthstone(*player);
}

void Zones::use_hearthstone(Player& player) {
    auto& state = player.get_or_add<ZoneState>();
    if (state.hearth_cast_end_ms != 0 || is_traveling(player) || !can_act(player)) {  // R20
        send_hearth_result(player, HearthstoneResult::HEARTH_NOT_ALLOWED, 0);
        return;
    }
    if (const auto now = now_s(); now < state.hearth_ready_at) {  // R19
        send_hearth_result(player, HearthstoneResult::HEARTH_COOLDOWN, static_cast<std::uint32_t>(state.hearth_ready_at - now));
        return;
    }
    state.hearth_cast_end_ms = world_.now_ms() + data_.rules.hearth_cast_s * 1000ull;
    busy_.insert(player.guid());
    send_hearth_result(player, HearthstoneResult::HEARTH_CASTING, data_.rules.hearth_cast_s);
}

void Zones::interrupt_hearth(Player& player) {
    auto* state = player.get<ZoneState>();
    if (!state || state->hearth_cast_end_ms == 0) return;
    state->hearth_cast_end_ms = 0;  // the cooldown is not spent (case 18)
    if (!state->trip) busy_.erase(player.guid());
    metrics().increment("hearth_interrupted_total");
    send_hearth_result(player, HearthstoneResult::HEARTH_INTERRUPTED, 0);
}

void Zones::finish_hearth(Player& player, ZoneState& state) {
    state.hearth_cast_end_ms = 0;
    state.hearth_ready_at = now_s() + data_.rules.hearth_cooldown_s;
    busy_.erase(player.guid());
    const ZoneInfo* from = zone_at(player.position);
    Position home = bind_point(player).position;
    if (const auto* terrain = world_.services().get<ITerrain>(); terrain && !terrain->is_walkable(home.map_id, home.x, home.y)) {
        // Bound before the city had walls: the inn may be somewhere else now.
        home = terrain->find_walkable_near(home.map_id, home.x, home.y, 48.0f).value_or(home);
    }
    teleport(player, home, TeleportCause::TELEPORT_HEARTHSTONE);
    send_hearth_result(player, HearthstoneResult::HEARTH_DONE, data_.rules.hearth_cooldown_s);
    metrics().increment("hearth_used_total");
    log::info("hearth.used", {{"result", "done"}, {"from_zone", from ? from->zone_id : 0u}});
}

// ----------------------------------------------------------------- taxi ---

const TaxiNetwork& Zones::taxi(std::uint32_t map_id) const {
    auto it = networks_.find(map_id);
    if (it != networks_.end()) return it->second;
    const std::string pattern = data_.rules.taxi_node_name;
    auto points = pois(map_id);
    if (const auto* terrain = world_.services().get<ITerrain>()) {
        for (auto& poi : points) {  // the post house is a mark of the plan, if there is one
            const auto post = terrain->mark(poi.key, "flight");
            if (!post) continue;
            const bool in_front = terrain->is_walkable(post->map_id, post->x, post->y + 1.0f);
            poi.x = post->x;  // arrive in front of its master, not on top of it
            poi.y = post->y + (in_front ? 1.0f : 0.0f);
        }
    }
    auto network = TaxiNetwork::build(points, [&](const PointOfInterest& poi) {
        const ZoneInfo* zone = zone_at(at(poi.map_id, poi.x, poi.y));
        std::string name = pattern;
        const std::string where = !poi.name.empty() ? poi.name : zone ? zone->name : "?";
        if (auto pos = name.find("{zone}"); pos != std::string::npos) name.replace(pos, 6, where);
        return name;
    });
    return networks_.emplace(map_id, std::move(network)).first->second;
}

bool Zones::node_usable(const Player& player, const ZoneState& state, const TaxiNode& node) const {
    return state.taxi_nodes.contains(node.node_id) && (node.faction == Faction::none || node.faction == player.faction);
}

void Zones::send_taxi_nodes(Player& player, const TaxiNode& current) {
    auto& state = player.get_or_add<ZoneState>();
    if (current.faction != Faction::none && current.faction != player.faction) return;  // R22
    if (state.taxi_nodes.insert(current.node_id).second) {
        const auto guid = static_cast<std::int64_t>(player.guid().counter());
        const auto node_id = current.node_id;
        const auto when = db::unix_now();
        world_.characters_db().post([guid, node_id, when](db::Database& db) {
            db.prepare("INSERT OR IGNORE INTO character_taxi_node (guid, node_id, discovered_at) VALUES (?1, ?2, ?3)")
                .bind(1, guid)
                .bind(2, node_id)
                .bind(3, when)
                .run();
        });
        ByteBuffer d;
        d.write_u32(current.node_id);
        d.write_string(current.name);
        world_.send_to(player, {Opcode::SMSG_TAXI_NODE_DISCOVERED, std::move(d)});
    }
    const TaxiNetwork& network = taxi(current.position.map_id);
    auto usable = [&](const TaxiNode& n) { return node_usable(player, state, n); };
    struct Destination {
        const TaxiNode* node;
        std::uint32_t price, duration;
    };
    std::vector<Destination> destinations;
    for (const auto& node : network.nodes()) {
        if (node.node_id == current.node_id || !usable(node)) continue;
        const auto route = network.route(current.node_id, node.node_id, usable);
        if (route.empty()) continue;
        const float length = network.length(route);
        destinations.push_back({&node, data_.rules.taxi_price(length),
                                static_cast<std::uint32_t>(std::ceil(length / data_.rules.taxi_speed))});
    }
    if (destinations.size() > 255) destinations.resize(255);  // array count is a u8
    ByteBuffer b;
    b.write_u32(current.node_id);
    b.write_u8(static_cast<std::uint8_t>(destinations.size()));
    for (const auto& d : destinations) {
        b.write_u32(d.node->node_id);
        b.write_string(d.node->name);
        b.write_u32(d.price);
        b.write_u32(d.duration);
    }
    world_.send_to(player, {Opcode::SMSG_TAXI_NODES, std::move(b)});
}

void Zones::send_taxi_result(const Player& player, TaxiResult result, std::uint32_t dest, std::uint32_t duration_s) {
    ByteBuffer b;
    b.write_u8(static_cast<std::uint8_t>(result));
    b.write_u32(dest);
    b.write_u32(duration_s);
    world_.send_to(player, {Opcode::SMSG_TAXI_RESULT, std::move(b)});
}

void Zones::handle_taxi_nodes(Session& session, Packet& packet) {
    Player* player = world_.player_of(session);
    const auto npc_guid = packet.payload.read_u64();
    if (!player || !npc_guid) return;
    Creature* npc = world_.find_creature(ObjectGuid{*npc_guid});
    const auto* creatures = world_.services().get<ICreatures>();
    if (!npc || !creatures || !creatures->can_interact(*player, *npc, NpcFlag::flight_master)) {
        metrics().increment("taxi_hello_rejected_total");
        return;
    }
    if (const TaxiNode* node = taxi(npc->position.map_id).nearest(npc->position, data_.rules.taxi_master_search_radius)) {
        send_taxi_nodes(*player, *node);
    }
}

void Zones::handle_activate_taxi(Session& session, Packet& packet) {
    Player* player = world_.player_of(session);
    const auto npc_guid = packet.payload.read_u64();
    const auto dest = packet.payload.read_u32();
    if (!player || !npc_guid || !dest) return;
    auto& state = player->get_or_add<ZoneState>();
    auto reject = [&](TaxiResult result) {
        metrics().increment("taxi_rejected_total");
        send_taxi_result(*player, result, *dest, 0);
    };

    Creature* npc = world_.find_creature(ObjectGuid{*npc_guid});
    const auto* creatures = world_.services().get<ICreatures>();
    if (!npc || !creatures || !creatures->has_npc_flag(*npc, NpcFlag::flight_master)) return reject(TaxiResult::TAXI_NOT_A_MASTER);
    if (!creatures->can_interact(*player, *npc, NpcFlag::flight_master)) return reject(TaxiResult::TAXI_TOO_FAR);
    if (is_traveling(*player) || state.hearth_cast_end_ms != 0 || !can_act(*player)) return reject(TaxiResult::TAXI_NOT_ALLOWED);

    const TaxiNetwork& network = taxi(npc->position.map_id);
    const TaxiNode* from = network.nearest(npc->position, data_.rules.taxi_master_search_radius);
    const TaxiNode* to = network.node(*dest);
    auto usable = [&](const TaxiNode& n) { return node_usable(*player, state, n); };
    if (!from || !to || !usable(*from) || !usable(*to)) return reject(TaxiResult::TAXI_UNKNOWN_NODE);  // case 16
    const auto route = network.route(from->node_id, to->node_id, usable);
    if (route.empty()) return reject(TaxiResult::TAXI_NO_ROUTE);

    const float length = network.length(route);
    const std::uint32_t price = data_.rules.taxi_price(length);
    // R23: charged in the same step that starts the trip; no money system = free.
    if (auto* money = world_.services().get<IMoney>()) {
        if (money->money(*player) < price || !money->modify_money(*player, -static_cast<std::int64_t>(price), MoneyReason::other)) {
            return reject(TaxiResult::TAXI_NOT_ENOUGH_MONEY);
        }
    } else {
        log::warn("travel.free", {{"reason", "no IMoney"}});
    }

    ZoneState::Trip trip;
    trip.path.push_back(player->position);
    for (auto id : route) trip.path.push_back(network.node(id)->position);
    trip.dest_node = to->node_id;
    trip.price = price;
    trip.length = length;
    state.trip = std::move(trip);
    busy_.insert(player->guid());
    const auto duration = static_cast<std::uint32_t>(std::ceil(length / data_.rules.taxi_speed));
    send_taxi_result(*player, TaxiResult::TAXI_OK, to->node_id, duration);
    metrics().increment("travel_trips_total");
    metrics().increment("money_spent_travel_total", price);
    log::info("travel.started", {{"kind", "post"}, {"from_node", from->node_id}, {"to_node", to->node_id},
                                 {"length_tiles", static_cast<double>(length)}, {"price", price}});
}

void Zones::advance_trip(Player& player, ZoneState& state, float budget) {
    auto& trip = *state.trip;
    Position position = player.position;
    while (budget > 0.0f && trip.next < trip.path.size()) {
        const Position& target = trip.path[trip.next];
        const float d = tile_distance(position, target);
        if (d <= budget) {
            budget -= d;
            position.x = target.x;
            position.y = target.y;
            ++trip.next;
        } else {
            position.facing = facing_towards(position, target);
            position.x += (target.x - position.x) * (budget / d);
            position.y += (target.y - position.y) * (budget / d);
            budget = 0.0f;
        }
    }
    if (trip.next >= trip.path.size()) {
        end_trip(player, state);
        return;
    }
    move_server_side(player, position);
}

void Zones::end_trip(Player& player, ZoneState& state) {
    const auto trip = *state.trip;
    state.trip.reset();
    busy_.erase(player.guid());
    Position destination = trip.path.back();
    destination.facing = player.position.facing;
    teleport(player, destination, TeleportCause::TELEPORT_TAXI_ARRIVAL);  // the client takes control again
    log::info("travel.arrived", {{"kind", "post"}, {"to_node", trip.dest_node},
                                 {"length_tiles", static_cast<double>(trip.length)}, {"price", trip.price}});
}

void Zones::update(std::chrono::milliseconds elapsed) {
    ships_.update();
    const std::vector<ObjectGuid> busy(busy_.begin(), busy_.end());
    for (const auto guid : busy) {
        Player* player = world_.find_player(guid);
        if (!player) {
            busy_.erase(guid);
            continue;
        }
        auto& state = player->get_or_add<ZoneState>();
        if (state.hearth_cast_end_ms != 0 && world_.now_ms() >= state.hearth_cast_end_ms) finish_hearth(*player, state);
        if (state.trip) advance_trip(*player, state, data_.rules.taxi_speed * static_cast<float>(elapsed.count()) / 1000.0f);
    }
}

}  // namespace tf::zones
