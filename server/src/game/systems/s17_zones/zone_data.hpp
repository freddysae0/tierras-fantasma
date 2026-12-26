// Content of system 17 (docs/sistemas/17-mundo-zonas-y-viaje.md):
// server/data/s17_zones/zones.json and travel.json, parsed and validated.
//
// Like AreaTable.dbc in WoW: a zone has a name, a level range, an owner and
// flags (sanctuary, rest area). Here a zone groups several regions (the
// Voronoi provinces of system 22); while 22 gives no regions, rectangles in
// the data say which zone a position belongs to.
#pragma once

#include "game/core/contracts/s17_zones.hpp"
#include "game/core/contracts/s22_terrain.hpp"
#include "game/systems/s17_zones/ship_lines.hpp"

#include <nlohmann/json.hpp>

#include <cstdint>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

namespace tf::zones {

enum class ZoneKind : std::uint8_t { starter, capital, leveled, contested };

struct ZoneDef {
    ZoneInfo info;
    ZoneKind kind = ZoneKind::leveled;
    std::uint8_t race_id = 0;  // starter and capital zones
    std::uint32_t map_id = 0;
    float x0 = 0, y0 = 0, x1 = 0, y1 = 0;  // fallback rectangle [x0, x1) x [y0, y1); empty if it has none

    bool contains(const Position& p) const {
        return p.map_id == map_id && p.x >= x0 && p.x < x1 && p.y >= y0 && p.y < y1;
    }
};

struct TravelRules {
    std::uint8_t pvp_min_level = 10;
    float capital_rest_radius = 24.0f;
    float start_rest_radius = 8.0f;
    float town_rest_radius = 8.0f;      // around the mark "inn" of a town
    float place_margin = 4.0f;          // tiles from the plan of a place where you are already "there" (up to 8)
    float start_place_radius = 24.0f;   // the start locations have no plan
    std::uint32_t hearth_cast_s = 10;
    std::uint32_t hearth_cooldown_s = 1800;
    float taxi_speed = 12.0f;  // tiles per second
    std::uint32_t taxi_copper_per_tile = 2;
    std::uint32_t taxi_min_price = 10;
    float taxi_master_search_radius = 12.0f;
    std::string taxi_node_name = "{zone}";

    std::uint32_t taxi_price(float length_tiles) const;
};

struct ZoneData {
    std::vector<ZoneDef> zones;                               // in data order (rectangle priority)
    std::unordered_map<std::uint32_t, std::uint32_t> region_zones;  // forced region -> zone
    std::vector<PointOfInterest> fallback_pois;               // used while 22 gives none
    TravelRules rules;
    ShipLines ships;                                          // ships.json, parsed apart

    const ZoneDef* find(std::uint32_t zone_id) const;
    // First zone whose rectangle contains the position.
    const ZoneDef* at_rect(const Position& position) const;
    // The zone that a region of this kind belongs to: the starter or capital
    // zone of `race_id`, or the first leveled zone of `owner` (none = contested).
    // For worlds without designed zones (RegionInfo::zone_id is 0).
    const ZoneDef* for_kind(ZoneKind kind, std::uint8_t race_id, Faction owner) const;
};

// nullopt and `error` set if anything is missing or inconsistent.
std::optional<ZoneData> parse_zone_data(const nlohmann::json& zones, const nlohmann::json& travel, std::string& error);

Faction parse_faction(const std::string& text);

}  // namespace tf::zones
