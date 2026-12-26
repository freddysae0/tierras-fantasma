// The designed places of the continent (docs/sistemas/22, "Lugares"): what
// stands where, read from server/data/s22_worldgen/places.json and the plans
// of server/data/s22_worldgen/structures/, plus the levels of each zone
// (server/data/s17_zones/zones.json). The generator stamps them on the land.
//
// The coordinates belong to one world (seed and size). In any other world only
// the capitals exist, each on the best ground of its region, and the regions
// keep the level they get from the distance to home.
#pragma once

#include "game/systems/s22_worldgen/blueprint.hpp"

#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace tf::worldgen {

struct PlaceDef {
    std::string key, name;
    PoiKind kind = PoiKind::landmark;
    Faction faction = Faction::none;
    std::uint8_t race_id = 0;               // start_location and capital
    std::int32_t x = 0, y = 0;              // tile where the origin of the plan goes
    std::uint32_t region_id = 0;            // province it belongs to; 0: the one it stands in
    std::shared_ptr<const Blueprint> plan;  // null: only a name
};

// The regions of a zone, with the levels it spreads over them.
struct ZoneRegions {
    std::uint32_t zone_id = 0;
    PoiKind home = PoiKind::landmark;  // start_location or capital: the region of that point of race_id
    std::uint8_t race_id = 0;
    std::uint8_t min_level = 1, max_level = 1;
    std::vector<std::uint32_t> regions;
};

// A road of the drawn world, between two places: corners it passes through.
struct Road {
    std::vector<std::pair<float, float>> points;
};

struct Places {
    std::uint64_t seed = 0;
    int map_chunks = 0;  // 0 = no designed world
    std::vector<PlaceDef> places;
    std::vector<ZoneRegions> zones;
    std::vector<Road> roads;  // server/data/s22_worldgen/roads.json
};

// Replaces "{name}" by its value in every text of a plan: a plan with
// "build_{race}_inn" serves every race. An unknown name stays as it is, and
// the plan is rejected later because that code does not exist.
nlohmann::json apply_style(const nlohmann::json& plan, const nlohmann::json& style);

// Everything the generator needs, from shared/data and server/data.
struct WorldSources {
    WorldgenData data;
    Places places;
};
std::optional<WorldSources> load_world_sources(const std::filesystem::path& shared_data,
                                               const std::filesystem::path& server_data, std::string& error);

}  // namespace tf::worldgen
