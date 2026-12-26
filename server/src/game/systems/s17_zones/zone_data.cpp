#include "game/systems/s17_zones/zone_data.hpp"

#include <algorithm>
#include <cmath>
#include <set>

namespace tf::zones {

namespace {

using nlohmann::json;

std::optional<ZoneKind> parse_kind(const std::string& text) {
    if (text == "starter") return ZoneKind::starter;
    if (text == "capital") return ZoneKind::capital;
    if (text == "leveled") return ZoneKind::leveled;
    if (text == "contested") return ZoneKind::contested;
    return std::nullopt;
}

std::optional<PoiKind> parse_poi_kind(const std::string& text) {
    if (text == "start_location") return PoiKind::start_location;
    if (text == "capital") return PoiKind::capital;
    if (text == "graveyard") return PoiKind::graveyard;
    if (text == "breach") return PoiKind::breach;
    return std::nullopt;
}

bool parse_zone(const json& z, ZoneDef& out, std::string& error) {
    const auto kind = parse_kind(z.value("kind", std::string()));
    const auto& rect = z.value("rect", json::array());
    // Its land is in the atlas (22); the rectangle is for worlds without one.
    const bool has_rect = rect.is_array() && rect.size() == 4;
    if (!kind || !z.contains("zone_id") || !z.contains("name") || (!has_rect && z.contains("rect"))) {
        error = "zona sin zone_id, name, kind válido, o con un rect que no son 4 números";
        return false;
    }
    out.info.zone_id = z["zone_id"].get<std::uint32_t>();
    out.info.name = z["name"].get<std::string>();
    out.info.min_level = z.value("min_level", std::uint8_t{1});
    out.info.max_level = z.value("max_level", std::uint8_t{1});
    out.info.owner = parse_faction(z.value("owner", std::string("none")));
    out.info.sanctuary = z.value("sanctuary", false);
    out.info.rest_area = z.value("rest_area", false);
    out.kind = *kind;
    out.info.capital = out.kind == ZoneKind::capital;  // 14: the trade channel works only in capitals
    out.race_id = z.value("race_id", std::uint8_t{0});
    out.map_id = z.value("map_id", std::uint32_t{0});
    if (has_rect) {
        out.x0 = rect[0].get<float>();
        out.y0 = rect[1].get<float>();
        out.x1 = rect[2].get<float>();
        out.y1 = rect[3].get<float>();
    }
    if (out.info.min_level == 0 || out.info.min_level > out.info.max_level ||
        (has_rect && (out.x0 >= out.x1 || out.y0 >= out.y1))) {
        error = "zona " + std::to_string(out.info.zone_id) + ": niveles o rectángulo incoherentes";
        return false;
    }
    const bool contested = out.info.owner == Faction::none;
    if (contested != (out.kind == ZoneKind::contested)) {
        error = "zona " + std::to_string(out.info.zone_id) + ": solo las zonas contested tienen owner none";
        return false;
    }
    return true;
}

}  // namespace

Faction parse_faction(const std::string& text) {
    if (text == "seal") return Faction::seal;
    if (text == "veil") return Faction::veil;
    return Faction::none;
}

std::uint32_t TravelRules::taxi_price(float length_tiles) const {
    const auto by_length = static_cast<std::uint32_t>(std::ceil(length_tiles * static_cast<float>(taxi_copper_per_tile)));
    return std::max(taxi_min_price, by_length);
}

const ZoneDef* ZoneData::find(std::uint32_t zone_id) const {
    auto it = std::find_if(zones.begin(), zones.end(), [&](const ZoneDef& z) { return z.info.zone_id == zone_id; });
    return it == zones.end() ? nullptr : &*it;
}

const ZoneDef* ZoneData::at_rect(const Position& position) const {
    auto it = std::find_if(zones.begin(), zones.end(), [&](const ZoneDef& z) { return z.contains(position); });
    return it == zones.end() ? nullptr : &*it;
}

const ZoneDef* ZoneData::for_kind(ZoneKind kind, std::uint8_t race_id, Faction owner) const {
    for (const auto& zone : zones) {
        if (zone.kind != kind) continue;
        if ((kind == ZoneKind::starter || kind == ZoneKind::capital) && zone.race_id == race_id) return &zone;
        if (kind == ZoneKind::leveled && zone.info.owner == owner) return &zone;
        if (kind == ZoneKind::contested) return &zone;
    }
    return nullptr;
}

std::optional<ZoneData> parse_zone_data(const json& zones, const json& travel, std::string& error) {
    try {
        ZoneData data;
        std::set<std::uint32_t> ids;
        std::set<std::uint8_t> starter_races;
        for (const auto& z : zones.at("zones")) {
            ZoneDef zone;
            if (!parse_zone(z, zone, error)) return std::nullopt;
            if (!ids.insert(zone.info.zone_id).second) {
                error = "zone_id repetido: " + std::to_string(zone.info.zone_id);
                return std::nullopt;
            }
            if (zone.kind == ZoneKind::starter) starter_races.insert(zone.race_id);
            data.zones.push_back(std::move(zone));
        }
        // Decision C5: the 8 starter zones (one per race) on one continent.
        if (starter_races.size() != 8 || *starter_races.begin() != 1 || *starter_races.rbegin() != 8) {
            error = "hacen falta 8 zonas iniciales, una por raza (1-8)";
            return std::nullopt;
        }
        if (!data.for_kind(ZoneKind::leveled, 0, Faction::seal) || !data.for_kind(ZoneKind::leveled, 0, Faction::veil) ||
            !data.for_kind(ZoneKind::contested, 0, Faction::none)) {
            error = "hace falta una zona leveled por facción y una contested";
            return std::nullopt;
        }
        for (const auto& entry : zones.value("region_zones", json::array())) {
            const auto zone_id = entry.at("zone_id").get<std::uint32_t>();
            if (!data.find(zone_id)) {
                error = "region_zones apunta a una zona que no existe: " + std::to_string(zone_id);
                return std::nullopt;
            }
            data.region_zones[entry.at("region_id").get<std::uint32_t>()] = zone_id;
        }
        for (const auto& p : zones.value("fallback_pois", json::array())) {
            const auto kind = parse_poi_kind(p.at("kind").get<std::string>());
            if (!kind) {
                error = "fallback_pois: kind desconocido";
                return std::nullopt;
            }
            PointOfInterest poi;
            poi.poi_id = p.at("poi_id").get<std::uint32_t>();
            poi.kind = *kind;
            poi.map_id = p.value("map_id", std::uint32_t{0});
            poi.x = p.at("x").get<float>();
            poi.y = p.at("y").get<float>();
            poi.faction = parse_faction(p.value("faction", std::string("none")));
            poi.race_id = p.value("race_id", std::uint8_t{0});
            data.fallback_pois.push_back(poi);
        }

        TravelRules& r = data.rules;
        r.pvp_min_level = travel.at("pvp_min_level").get<std::uint8_t>();
        r.capital_rest_radius = travel.at("rest").at("capital_radius").get<float>();
        r.start_rest_radius = travel.at("rest").at("start_location_radius").get<float>();
        r.town_rest_radius = travel.at("rest").at("town_inn_radius").get<float>();
        r.place_margin = travel.at("places").at("margin").get<float>();
        r.start_place_radius = travel.at("places").at("start_location_radius").get<float>();
        const auto& hearth = travel.at("hearthstone");
        r.hearth_cast_s = hearth.at("cast_s").get<std::uint32_t>();
        r.hearth_cooldown_s = hearth.at("cooldown_s").get<std::uint32_t>();
        const auto& taxi = travel.at("taxi");
        r.taxi_speed = taxi.at("speed_tiles_per_s").get<float>();
        r.taxi_copper_per_tile = taxi.at("copper_per_tile").get<std::uint32_t>();
        r.taxi_min_price = taxi.at("min_price").get<std::uint32_t>();
        r.taxi_master_search_radius = taxi.at("master_search_radius").get<float>();
        r.taxi_node_name = taxi.at("node_name").get<std::string>();
        if (r.taxi_speed <= 0.0f) {
            error = "taxi.speed_tiles_per_s debe ser positivo";
            return std::nullopt;
        }
        return data;
    } catch (const std::exception& e) {
        error = e.what();
        return std::nullopt;
    }
}

}  // namespace tf::zones
