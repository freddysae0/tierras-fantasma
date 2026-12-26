#include "game/systems/s22_worldgen/worldgen_data.hpp"

#include <algorithm>
#include <map>
#include <fstream>

namespace tf::worldgen {

using nlohmann::json;

std::optional<std::uint8_t> TerrainCatalog::find(const std::string& code) const {
    for (std::size_t id = 0; id < by_id.size(); ++id) {
        if (exists[id] && by_id[id].code == code) return static_cast<std::uint8_t>(id);
    }
    return std::nullopt;
}

std::optional<json> read_json_file(const std::filesystem::path& path, std::string& error) {
    std::ifstream file(path, std::ios::binary);
    if (!file) {
        error = "cannot open " + path.string();
        return std::nullopt;
    }
    json parsed = json::parse(file, nullptr, /*allow_exceptions=*/false);
    if (parsed.is_discarded()) {
        error = "invalid JSON in " + path.string();
        return std::nullopt;
    }
    return parsed;
}

namespace {

std::optional<PoiKind> poi_kind_from(const std::string& code) {
    if (code == "start_location") return PoiKind::start_location;
    if (code == "capital") return PoiKind::capital;
    if (code == "graveyard") return PoiKind::graveyard;
    if (code == "breach") return PoiKind::breach;
    return std::nullopt;
}

float number(const json& object, const char* key, float fallback) {
    return static_cast<float>(object.value(key, static_cast<double>(fallback)));
}

// The real parser; json::exception from a wrong type is turned into `error` by the caller.
bool parse(const json& terrain_json, const json& objects_json, const json& characters_json, const json& worldgen_json,
           WorldgenData& out, std::string& error) {
    // Terrain catalogue.
    for (const auto& t : terrain_json.at("terrains")) {
        const int id = t.at("id").get<int>();
        if (id < 0 || id > 255) {
            error = "terrain id out of range: " + std::to_string(id);
            return false;
        }
        TerrainType& type = out.terrain.by_id[static_cast<std::size_t>(id)];
        type.id = static_cast<std::uint8_t>(id);
        type.code = t.at("code").get<std::string>();
        type.walkable = t.value("walkable", true);
        type.water = type.code.rfind("water_", 0) == 0;
        type.swim = t.value("swim", false);
        out.terrain.exists[static_cast<std::size_t>(id)] = true;
    }
    auto terrain_id = [&](const std::string& code) -> std::optional<std::uint8_t> {
        auto id = out.terrain.find(code);
        if (!id) error = "unknown terrain code: " + code;
        return id;
    };

    // Object catalogue.
    std::vector<std::pair<std::string, std::uint16_t>> object_codes;
    for (const auto& o : objects_json.at("objects")) {
        const auto id = o.at("id").get<std::uint16_t>();
        object_codes.emplace_back(o.at("code").get<std::string>(), id);
        out.object_kinds.push_back(id);
    }
    auto object_id = [&](const std::string& code) -> std::optional<std::uint16_t> {
        for (const auto& [c, id] : object_codes) {
            if (c == code) return id;
        }
        error = "unknown object code: " + code;
        return std::nullopt;
    };

    // Races and their faction (start locations).
    for (const auto& r : characters_json.at("races")) {
        RaceStart race;
        race.race_id = r.at("race_id").get<std::uint8_t>();
        race.faction = static_cast<Faction>(r.at("faction").get<std::uint8_t>());
        out.races.push_back(race);
    }

    // Generator parameters.
    GeneratorSettings& s = out.settings;
    s.generator_version = worldgen_json.at("generator_version").get<std::uint32_t>();
    const json& continent = worldgen_json.at("continent");
    s.continent_scale = number(continent, "scale", s.continent_scale);
    s.continent_octaves = continent.value("octaves", s.continent_octaves);
    s.warp_scale = number(continent, "warp_scale", s.warp_scale);
    s.warp_strength = number(continent, "warp_strength", s.warp_strength);
    s.land_bias = number(continent, "land_bias", s.land_bias);
    s.falloff_radius_x = number(continent, "falloff_radius_x", s.falloff_radius_x);
    s.falloff_radius_y = number(continent, "falloff_radius_y", s.falloff_radius_y);
    s.falloff_strength = number(continent, "falloff_strength", s.falloff_strength);

    const json& climate = worldgen_json.at("climate");
    s.temperature_scale = number(climate, "temperature_scale", s.temperature_scale);
    s.temperature_noise = number(climate, "temperature_noise", s.temperature_noise);
    s.altitude_cooling = number(climate, "altitude_cooling", s.altitude_cooling);
    s.moisture_scale = number(climate, "moisture_scale", s.moisture_scale);
    s.detail_scale = number(climate, "detail_scale", s.detail_scale);

    const json& rivers = worldgen_json.at("rivers");
    s.river_scale = number(rivers, "scale", s.river_scale);
    s.river_width = number(rivers, "width", s.river_width);
    s.river_elevation_min = number(rivers, "elevation_min", s.river_elevation_min);
    s.river_elevation_max = number(rivers, "elevation_max", s.river_elevation_max);
    auto river_terrain = terrain_id(rivers.at("terrain").get<std::string>());
    if (!river_terrain) return false;
    s.river_terrain = *river_terrain;

    for (const auto& b : worldgen_json.at("biomes")) {
        Biome biome;
        biome.id = b.at("id").get<std::uint8_t>();
        biome.code = b.at("code").get<std::string>();
        biome.elevation_min = number(b, "elevation_min", biome.elevation_min);
        biome.elevation_max = number(b, "elevation_max", biome.elevation_max);
        biome.temperature_min = number(b, "temperature_min", biome.temperature_min);
        biome.temperature_max = number(b, "temperature_max", biome.temperature_max);
        biome.moisture_min = number(b, "moisture_min", biome.moisture_min);
        biome.moisture_max = number(b, "moisture_max", biome.moisture_max);
        auto ground = terrain_id(b.at("ground").get<std::string>());
        if (!ground) return false;
        biome.ground = *ground;
        if (b.contains("secondary")) {
            biome.secondary = terrain_id(b.at("secondary").get<std::string>());
            if (!biome.secondary) return false;
            biome.secondary_threshold = number(b, "secondary_threshold", 1.0f);
        }
        biome.zones = b.value("zones", std::vector<std::uint32_t>{});
        biome.object_density = number(b, "object_density", 0.0f);
        for (const auto& o : b.value("objects", json::array())) {
            auto kind = object_id(o.at("kind").get<std::string>());
            if (!kind) return false;
            ObjectChance chance{*kind, o.value("weight", 1u)};
            biome.total_weight += chance.weight;
            biome.objects.push_back(chance);
        }
        s.biomes.push_back(std::move(biome));
    }
    if (s.biomes.empty()) {
        error = "worldgen.json has no biomes";
        return false;
    }

    const json& regions = worldgen_json.at("regions");
    s.region_cell_tiles = regions.value("cell_tiles", s.region_cell_tiles);
    s.tiles_per_level = number(regions, "tiles_per_level", s.tiles_per_level);
    s.max_level = regions.value("max_level", s.max_level);
    s.contested_band_tiles = number(regions, "contested_band_tiles", s.contested_band_tiles);
    if (s.region_cell_tiles < 16 || s.tiles_per_level <= 0.0f) {
        error = "invalid region settings";
        return false;
    }

    const json drawn = worldgen_json.value("atlas", json::object());
    s.coast_scale = number(drawn, "coast_scale", s.coast_scale);
    s.coast_noise = number(drawn, "coast_noise", s.coast_noise);
    s.relief_scale = number(drawn, "relief_scale", s.relief_scale);
    s.zone_temperature_noise = number(drawn, "temperature_noise", s.zone_temperature_noise);
    s.zone_moisture_noise = number(drawn, "moisture_noise", s.zone_moisture_noise);
    s.road_half_width = number(drawn, "road_half_width", s.road_half_width);
    s.breaches_per_zone = drawn.value("breaches_per_zone", s.breaches_per_zone);
    const auto road = terrain_id(drawn.value("road", std::string("dirt")));
    const auto bridge = terrain_id(drawn.value("bridge", std::string("deck")));
    if (!drawn.empty() && (!road || !bridge)) return false;
    if (road) s.road_terrain = *road;
    if (bridge) s.bridge_terrain = *bridge;
    error.clear();

    for (const auto& home : worldgen_json.at("faction_homes")) {
        const auto faction = static_cast<Faction>(home.at("faction").get<std::uint8_t>());
        const float x = number(home, "x", 0.5f);
        const float y = number(home, "y", 0.5f);
        if (faction == Faction::seal) {
            s.seal_home_x = x;
            s.seal_home_y = y;
        } else if (faction == Faction::veil) {
            s.veil_home_x = x;
            s.veil_home_y = y;
        }
    }

    for (const auto& m : worldgen_json.at("poi_marks")) {
        auto kind = poi_kind_from(m.at("kind").get<std::string>());
        if (!kind) {
            error = "unknown poi kind in poi_marks";
            return false;
        }
        PoiMark& mark = s.marks[static_cast<std::size_t>(*kind)];
        mark.radius = m.value("radius", 0);
        const auto code = m.value("terrain", std::string());
        if (!code.empty()) {
            mark.terrain = terrain_id(code);
            if (!mark.terrain) return false;
        }
    }
    return true;
}

}  // namespace

std::optional<Atlas> load_atlas(const json& atlas_json, const json& zones_json, std::string& error) {
    Atlas atlas;
    try {
        atlas.map_chunks = atlas_json.at("map_chunks").get<int>();
        const auto& rows = atlas_json.at("rows");
        atlas.side = static_cast<int>(rows.size());
        std::map<char, int> by_letter;
        std::vector<Atlas::Cell> climate;
        for (const auto& row : atlas_json.at("zones")) {
            AtlasZone zone;
            zone.zone_id = row.at("zone_id").get<std::uint32_t>();
            zone.continent_id = row.at("continent").get<std::uint8_t>();
            zone.way_in_x = row.at("way_in").at(0).get<int>();
            zone.way_in_y = row.at("way_in").at(1).get<int>();
            const auto& all = zones_json.at("zones");
            const auto def = std::find_if(all.begin(), all.end(), [&](const json& z) { return z.at("zone_id") == zone.zone_id; });
            if (def == all.end()) {
                error = "atlas.json: zone " + std::to_string(zone.zone_id) + " is not in zones.json";
                return std::nullopt;
            }
            const auto kind = def->at("kind").get<std::string>(), owner = def->at("owner").get<std::string>();
            zone.starter = kind == "starter";
            zone.capital = kind == "capital";
            zone.race_id = def->value("race_id", std::uint8_t{0});
            zone.faction = owner == "seal" ? Faction::seal : owner == "veil" ? Faction::veil : Faction::none;
            zone.min_level = def->at("min_level").get<std::uint8_t>();
            zone.max_level = def->at("max_level").get<std::uint8_t>();
            const auto& c = row.at("climate");
            climate.push_back({1.0f, c.at("temperature").get<float>(), c.at("moisture").get<float>(), c.at("height").get<float>()});
            by_letter[row.at("letter").get<std::string>().at(0)] = static_cast<int>(atlas.zones.size());
            atlas.zones.push_back(zone);
        }
        for (const auto& row : rows) {
            const auto line = row.get<std::string>();
            if (static_cast<int>(line.size()) != atlas.side) {
                error = "atlas.json: every row needs as many letters as rows there are";
                return std::nullopt;
            }
            for (const char letter : line) {
                const auto at = by_letter.find(letter);
                if (letter != '.' && at == by_letter.end()) {
                    error = std::string("atlas.json: no zone has the letter ") + letter;
                    return std::nullopt;
                }
                atlas.zone_of_cell.push_back(letter == '.' ? -1 : at->second);
            }
        }
        for (int j = 0; j < atlas.side; ++j) {
            for (int i = 0; i < atlas.side; ++i) {
                Atlas::Cell cell;
                int best = 1 << 30;
                for (int dj = -2; dj <= 2; ++dj) {  // the weather of a coast reaches the sea
                    for (int di = -2; di <= 2; ++di) {
                        const int zone = atlas.zone_index(i + di, j + dj), d = di * di + dj * dj;
                        if (zone < 0 || d >= best) continue;
                        best = d;
                        cell = climate[static_cast<std::size_t>(zone)];
                    }
                }
                cell.land = atlas.zone_index(i, j) >= 0 ? 1.0f : 0.0f;
                atlas.cells.push_back(cell);
            }
        }
    } catch (const std::exception& e) {
        error = std::string("atlas.json: ") + e.what();
        return std::nullopt;
    }
    return atlas;
}

std::optional<WorldgenData> load_worldgen_data(const json& terrain_json, const json& objects_json,
                                               const json& characters_json, const json& worldgen_json,
                                               std::string& error) {
    WorldgenData data;
    try {
        if (!parse(terrain_json, objects_json, characters_json, worldgen_json, data, error)) return std::nullopt;
    } catch (const json::exception& e) {
        error = std::string("worldgen data: ") + e.what();
        return std::nullopt;
    }
    return data;
}

}  // namespace tf::worldgen
