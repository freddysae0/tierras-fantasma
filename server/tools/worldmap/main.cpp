// Dumps the generated continent, to design content on it (cities, zones,
// dungeons) without walking 4096 tiles: regions and points of interest as JSON
// and, optionally, a map as a PPM image (one pixel per `step` tiles).
//
//   tf_worldmap [--seed 1347] [--chunks 64] [--ppm map.ppm] [--step 4] [--natural 1] [--check 1]
//
// --natural 1 leaves the designed places out: the bare land that
// tools/world/places.py needs to choose where they go. --check 1 walks the
// whole continent from the first start location of each faction and fails if a
// place, or a mark of it, cannot be reached on foot.
#include "game/systems/s22_worldgen/generator.hpp"
#include "game/systems/s22_worldgen/places.hpp"

#include <array>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

namespace wg = tf::worldgen;

namespace {

// Number of places and marks nobody can walk to.
int unreachable(const wg::WorldGenerator& world) {
    const int side = world.map_tiles();
    const auto at = [side](int x, int y) { return static_cast<std::size_t>(y) * static_cast<std::size_t>(side) + static_cast<std::size_t>(x); };
    std::vector<char> corner(static_cast<std::size_t>(side + 1) * static_cast<std::size_t>(side + 1));
    for (int y = 0; y <= side; ++y) {
        for (int x = 0; x <= side; ++x) {
            corner[static_cast<std::size_t>(y) * static_cast<std::size_t>(side + 1) + static_cast<std::size_t>(x)] =
                world.terrain().walkable(world.sample_corner(x, y).terrain) ? 1 : 0;
        }
    }
    const auto walkable = [&](int x, int y) {
        const auto row = static_cast<std::size_t>(y) * static_cast<std::size_t>(side + 1) + static_cast<std::size_t>(x);
        const auto next = row + static_cast<std::size_t>(side + 1);
        return corner[row] && corner[row + 1] && corner[next] && corner[next + 1];
    };
    int bad = 0;
    for (const auto faction : {tf::Faction::seal, tf::Faction::veil}) {
        std::vector<char> seen(static_cast<std::size_t>(side) * static_cast<std::size_t>(side));
        std::vector<std::pair<int, int>> open;
        for (const auto& poi : world.points_of_interest()) {
            if (poi.kind != tf::PoiKind::start_location || poi.faction != faction || !open.empty()) continue;
            open.emplace_back(static_cast<int>(poi.x), static_cast<int>(poi.y));
            seen[at(open[0].first, open[0].second)] = 1;
        }
        while (!open.empty()) {
            const auto [x, y] = open.back();
            open.pop_back();
            for (const auto& [nx, ny] : {std::pair{x + 1, y}, std::pair{x - 1, y}, std::pair{x, y + 1}, std::pair{x, y - 1}}) {
                if (nx < 0 || ny < 0 || nx >= side || ny >= side || seen[at(nx, ny)] || !walkable(nx, ny)) continue;
                seen[at(nx, ny)] = 1;
                open.emplace_back(nx, ny);
            }
        }
        const auto check = [&](const std::string& what, float x, float y) {
            if (seen[at(static_cast<int>(x), static_cast<int>(y))]) return;
            std::cerr << "cannot walk to " << what << " (" << x << ", " << y << ") from the start of faction "
                      << static_cast<int>(faction) << "\n";
            ++bad;
        };
        for (const auto& poi : world.points_of_interest()) {
            // The origin of a plan can be anything (a fountain); its marks cannot.
            const auto marks = world.marks_of(poi.key);
            if (marks.empty()) check("point " + std::to_string(poi.poi_id) + " " + poi.key, poi.x, poi.y);
            for (const auto& name : marks) {
                const auto mark = world.mark(poi.key, name);
                check(poi.key + "/" + name, mark->x, mark->y);
            }
        }
    }
    return bad;
}

}  // namespace

int main(int argc, char** argv) {
    std::uint64_t seed = 1347;
    int chunks = 64;
    int step = 4;
    std::string ppm;
    bool natural = false, check = false;
    for (int i = 1; i + 1 < argc; i += 2) {
        const std::string key = argv[i];
        const std::string value = argv[i + 1];
        if (key == "--seed") seed = std::strtoull(value.c_str(), nullptr, 10);
        else if (key == "--chunks") chunks = std::atoi(value.c_str());
        else if (key == "--ppm") ppm = value;
        else if (key == "--step") step = std::max(1, std::atoi(value.c_str()));
        else if (key == "--natural") natural = value == "1";
        else if (key == "--check") check = value == "1";
        else {
            std::cerr << "unknown option " << key << "\n";
            return 2;
        }
    }
    std::string error;
    const std::filesystem::path shared = TF_SHARED_DATA_DIR;
    const std::filesystem::path server_data = TF_DATA_DIR;
    auto terrain = wg::read_json_file(shared / "terrain.json", error);
    auto sources = wg::load_world_sources(shared, server_data, error);
    if (!terrain || !sources) {
        std::cerr << error << "\n";
        return 1;
    }
    sources->data.settings.seed = seed;
    sources->data.settings.map_chunks = chunks;
    if (natural) sources->places = {};
    wg::WorldGenerator generator(std::move(sources->data), std::move(sources->places));
    if (!generator.build_layout(error)) {
        std::cerr << error << "\n";
        return 1;
    }

    nlohmann::json out;
    out["seed"] = seed;
    out["map_tiles"] = generator.map_tiles();
    for (const auto& r : generator.regions()) {
        if (!r.land) continue;
        const auto biome = generator.sample_corner(static_cast<int>(r.center_x), static_cast<int>(r.center_y)).biome;
        std::string biome_code;
        for (const auto& b : generator.settings().biomes) {
            if (b.id == biome) biome_code = b.code;
        }
        out["regions"].push_back({{"id", r.region_id}, {"x", r.center_x}, {"y", r.center_y}, {"level", r.level},
                                  {"faction", static_cast<int>(r.faction)}, {"zone", r.zone_id}, {"biome", biome_code}});
    }
    for (const auto& p : generator.points_of_interest()) {
        out["pois"].push_back({{"id", p.poi_id}, {"kind", static_cast<int>(p.kind)}, {"x", p.x}, {"y", p.y},
                               {"region", p.region_id}, {"faction", static_cast<int>(p.faction)}, {"race", p.race_id}, {"key", p.key}, {"name", p.name}});
    }
    std::cout << out.dump(1) << "\n";

    if (!ppm.empty()) {
        std::array<std::array<unsigned char, 3>, 256> colors{};
        for (const auto& t : (*terrain)["terrains"]) {
            const auto rgb = std::stoul(t["color"].get<std::string>(), nullptr, 16);
            colors[t["id"].get<std::size_t>()] = {static_cast<unsigned char>(rgb >> 16),
                                                  static_cast<unsigned char>((rgb >> 8) & 0xff),
                                                  static_cast<unsigned char>(rgb & 0xff)};
        }
        const int n = generator.map_tiles() / step;
        std::ofstream file(ppm, std::ios::binary);
        file << "P6\n" << n << " " << n << "\n255\n";
        for (int y = 0; y < n; ++y) {
            for (int x = 0; x < n; ++x) {
                const auto& c = colors[generator.sample_corner(x * step, y * step).terrain];
                file.write(reinterpret_cast<const char*>(c.data()), 3);
            }
        }
    }
    return check && unreachable(generator) > 0 ? 1 : 0;
}
