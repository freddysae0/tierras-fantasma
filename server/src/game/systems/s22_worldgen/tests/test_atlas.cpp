// The drawn world (docs/sistemas/22-generacion-del-mundo.md, "Atlas";
// odd/tasks/mundo-grande.md): six continents where you level from 1 to 60
// without ever walking from a quiet meadow into a land that kills you.
#include "game/core/contracts/s17_zones.hpp"
#include "game/systems/s22_worldgen/tests/worldgen_test_helpers.hpp"
#include "tests/tf_test.hpp"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <iostream>
#include <map>
#include <set>

using namespace tf;
using namespace tf::worldgen;
using tf::test::TestWorld;
using tf::worldgen::test::terrain_of;

namespace {

struct Band {
    int min = 0, max = 0;
    std::string owner, kind;
};

nlohmann::json content(const char* file) {
    std::ifstream in(std::string(TF_DATA_DIR) + file);
    return nlohmann::json::parse(in);
}

std::map<std::uint32_t, Band> bands() {
    std::map<std::uint32_t, Band> out;
    const auto file = content("/s17_zones/zones.json");
    for (const auto& z : file.at("zones")) {
        out[z.at("zone_id")] = {z.at("min_level"), z.at("max_level"), z.at("owner"), z.at("kind")};
    }
    return out;
}

// Provinces you can walk between: dry land at both sides, 32 tiles apart.
std::set<std::pair<std::uint32_t, std::uint32_t>> borders(const WorldTerrain& terrain) {
    std::set<std::pair<std::uint32_t, std::uint32_t>> out;
    const int size = terrain.generator().map_tiles();
    const auto land_at = [&](int x, int y) -> std::uint32_t {
        const auto id = terrain.generator().region_at(static_cast<float>(x), static_cast<float>(y));
        const auto region = terrain.region(0, id);
        return region && region->land && terrain.generator().tile_is_land(x, y) ? id : 0;
    };
    for (int y = 0; y < size; y += 32) {
        for (int x = 0; x < size; x += 32) {
            const auto here = land_at(x, y);
            if (!here) continue;
            for (const auto& [nx, ny] : {std::pair{x + 32, y}, std::pair{x, y + 32}}) {
                const auto next = nx < size && ny < size ? land_at(nx, ny) : 0;
                if (next && next != here) out.insert(std::minmax(here, next));
            }
        }
    }
    return out;
}

}  // namespace

TF_TEST(atlas_every_zone_has_room_and_its_levels) {
    TestWorld tw({"s22_worldgen"});
    const WorldTerrain& terrain = terrain_of(tw);
    const auto zones = bands();
    std::map<std::uint32_t, int> provinces;
    for (const auto& region : terrain.regions(0)) {
        if (!region.land) continue;
        const auto zone = zones.find(region.zone_id);
        TF_CHECK(zone != zones.end());  // nobody's land has no creatures
        if (zone == zones.end()) continue;
        ++provinces[region.zone_id];
        TF_CHECK(region.level >= zone->second.min && region.level <= zone->second.max);
    }
    for (const auto& [id, band] : zones) {
        // 256 x 256 tiles each: a leveling zone is over a thousand tiles across.
        TF_CHECK(provinces[id] >= (band.kind == "capital" ? 1 : band.kind == "starter" ? 8 : id == 36 ? 4 : 16));
    }
}

// The complaint this world was made for: "ten metres away it goes from level 2 to level 8".
TF_TEST(atlas_walking_to_the_next_province_never_jumps_levels) {
    TestWorld tw({"s22_worldgen"});
    const WorldTerrain& terrain = terrain_of(tw);
    const auto zones = bands();
    int checked = 0;
    for (const auto& [a, b] : borders(terrain)) {
        const auto one = *terrain.region(0, a), two = *terrain.region(0, b);
        ++checked;
        if (one.zone_id == two.zone_id) {
            TF_CHECK(std::abs(one.level - two.level) <= 4);
            continue;
        }
        // Two zones that touch have bands that meet; between any others there is water.
        const Band& p = zones.at(one.zone_id);
        const Band& q = zones.at(two.zone_id);
        const int gap = std::max(p.min, q.min) - std::min(p.max, q.max);
        if (gap > kLevelGap) std::cout << "    zones " << one.zone_id << " and " << two.zone_id << " touch, levels " << int{one.level} << " and " << int{two.level} << "\n";
        TF_CHECK(gap <= kLevelGap);
    }
    TF_CHECK(checked > 800);
}

TF_TEST(atlas_each_faction_has_land_for_every_level) {
    const auto zones = bands();
    for (const std::string faction : {"seal", "veil"}) {
        for (int level = 1; level <= 60; ++level) {
            const bool own = std::any_of(zones.begin(), zones.end(), [&](const auto& z) {
                return z.second.kind != "capital" && level >= z.second.min && level <= z.second.max &&
                       (z.second.owner == faction || z.second.owner == "none");
            });
            if (!own) std::cout << "    " << faction << " has nowhere to go at level " << level << "\n";
            TF_CHECK(own);
        }
    }
}

// Every continent is one ship, or several, away from any other, for everyone.
TF_TEST(atlas_ships_join_all_the_continents) {
    TestWorld tw({"s22_worldgen"});
    const WorldTerrain& terrain = terrain_of(tw);
    std::set<std::uint8_t> continents;
    for (const auto& region : terrain.regions(0)) {
        if (region.land) continents.insert(region.continent_id);
    }
    TF_CHECK_EQ(continents.size(), 6u);
    std::set<std::uint8_t> reached{*continents.begin()};
    const auto file = content("/s17_zones/ships.json");
    for (std::size_t round = 0; round < continents.size(); ++round) {
        for (const auto& route : file.at("routes")) {
            std::vector<std::uint8_t> ends;
            for (const auto& end : route.at("ends")) {
                const auto port = terrain.place(end.at("port").get<std::string>());
                TF_CHECK(port.has_value());
                if (port) ends.push_back(port->continent_id);
            }
            if (ends.size() != 2) continue;
            if (reached.contains(ends[0])) reached.insert(ends[1]);
            if (reached.contains(ends[1])) reached.insert(ends[0]);
        }
    }
    TF_CHECK(reached == continents);
}

TF_TEST(atlas_battles_are_fought_where_there_is_a_breach) {
    TestWorld tw({"s22_worldgen"});
    const WorldTerrain& terrain = terrain_of(tw);
    std::set<std::uint32_t> open, used;
    for (const auto& breach : terrain.points_of_interest(0, PoiKind::breach)) open.insert(breach.region_id);
    const auto file = content("/s18_breaches/brechas.json");
    for (const auto& brecha : file.at("brechas")) {
        const auto region = brecha.at("region_id").get<std::uint32_t>();
        TF_CHECK(open.contains(region));
        TF_CHECK(used.insert(region).second);
    }
}
