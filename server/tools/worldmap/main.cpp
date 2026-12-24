// Dumps the generated continent, to design content on it (cities, zones,
// dungeons) without walking 4096 tiles: regions and points of interest as JSON
// and, optionally, a map as a PPM image (one pixel per `step` tiles).
//
//   tf_worldmap [--seed 1347] [--chunks 64] [--ppm map.ppm] [--step 4]
#include "game/systems/s22_worldgen/generator.hpp"

#include <array>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>

namespace wg = tf::worldgen;

int main(int argc, char** argv) {
    std::uint64_t seed = 1347;
    int chunks = 64;
    int step = 4;
    std::string ppm;
    for (int i = 1; i + 1 < argc; i += 2) {
        const std::string key = argv[i];
        const std::string value = argv[i + 1];
        if (key == "--seed") seed = std::strtoull(value.c_str(), nullptr, 10);
        else if (key == "--chunks") chunks = std::atoi(value.c_str());
        else if (key == "--ppm") ppm = value;
        else if (key == "--step") step = std::max(1, std::atoi(value.c_str()));
        else {
            std::cerr << "unknown option " << key << "\n";
            return 2;
        }
    }
    std::string error;
    const std::filesystem::path shared = TF_SHARED_DATA_DIR;
    const std::filesystem::path server_data = TF_DATA_DIR;
    auto terrain = wg::read_json_file(shared / "terrain.json", error);
    auto objects = wg::read_json_file(shared / "world_objects.json", error);
    auto characters = wg::read_json_file(shared / "characters.json", error);
    auto settings = wg::read_json_file(server_data / "s22_worldgen" / "worldgen.json", error);
    if (!terrain || !objects || !characters || !settings) {
        std::cerr << error << "\n";
        return 1;
    }
    auto data = wg::load_worldgen_data(*terrain, *objects, *characters, *settings, error);
    if (!data) {
        std::cerr << error << "\n";
        return 1;
    }
    data->settings.seed = seed;
    data->settings.map_chunks = chunks;
    wg::WorldGenerator generator(std::move(*data));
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
                                  {"faction", static_cast<int>(r.faction)}, {"biome", biome_code}});
    }
    for (const auto& p : generator.points_of_interest()) {
        out["pois"].push_back({{"id", p.poi_id}, {"kind", static_cast<int>(p.kind)}, {"x", p.x}, {"y", p.y},
                               {"region", p.region_id}, {"faction", static_cast<int>(p.faction)}, {"race", p.race_id}});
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
    return 0;
}
