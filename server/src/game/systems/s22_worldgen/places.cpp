#include "game/systems/s22_worldgen/places.hpp"

#include <map>
#include <set>
#include <utility>

namespace tf::worldgen {

using nlohmann::json;

namespace {

std::optional<PoiKind> place_kind(const std::string& code) {
    static const std::map<std::string, PoiKind> kinds{
        {"start_location", PoiKind::start_location}, {"capital", PoiKind::capital},
        {"town", PoiKind::town},                     {"hamlet", PoiKind::hamlet},
        {"camp", PoiKind::camp},                     {"dungeon", PoiKind::dungeon},
        {"landmark", PoiKind::landmark},             {"port", PoiKind::port}};
    const auto it = kinds.find(code);
    return it == kinds.end() ? std::nullopt : std::optional(it->second);
}

std::optional<Faction> place_faction(const std::string& code) {
    if (code == "seal") return Faction::seal;
    if (code == "veil") return Faction::veil;
    if (code == "none") return Faction::none;
    return std::nullopt;
}

std::string styled(std::string text, const json& style) {
    for (std::size_t open = text.find('{'); open != std::string::npos; open = text.find('{', open + 1)) {
        const auto close = text.find('}', open);
        if (close == std::string::npos) break;
        const auto value = style.find(text.substr(open + 1, close - open - 1));
        if (value != style.end()) text.replace(open, close - open + 1, value->get<std::string>());
    }
    return text;
}

// Plans are shared: 14 towns come from a few files and styles.
class PlanShelf {
public:
    PlanShelf(const std::filesystem::path& folder, const TerrainCatalog& terrain, const ObjectTypes& objects,
              const json& styles, std::string& error)
        : folder_(folder), terrain_(terrain), objects_(objects), styles_(styles), error_(error) {}

    std::shared_ptr<const Blueprint> get(const std::string& plan, const std::string& style) {
        auto& slot = shelf_[{plan, style}];
        if (slot) return slot;
        auto file = files_.find(plan);
        if (file == files_.end()) {
            auto parsed = read_json_file(folder_ / (plan + ".json"), error_);
            if (!parsed) return nullptr;
            file = files_.emplace(plan, std::move(*parsed)).first;
        }
        if (!style.empty() && !styles_.contains(style)) {
            error_ = "unknown style \"" + style + "\" for plan " + plan;
            return nullptr;
        }
        auto blueprint = parse_blueprint(style.empty() ? file->second : apply_style(file->second, styles_.at(style)),
                                         terrain_, objects_, error_);
        if (!blueprint) {
            error_ = plan + " (" + style + "): " + error_;
            return nullptr;
        }
        slot = std::make_shared<const Blueprint>(std::move(*blueprint));
        return slot;
    }

private:
    std::filesystem::path folder_;
    const TerrainCatalog& terrain_;
    const ObjectTypes& objects_;
    const json& styles_;
    std::string& error_;
    std::map<std::string, json> files_;
    std::map<std::pair<std::string, std::string>, std::shared_ptr<const Blueprint>> shelf_;
};

bool parse_places(const json& file, PlanShelf& shelf, Places& out, std::string& error) {
    out.seed = file.at("seed").get<std::uint64_t>();
    out.map_chunks = file.at("map_chunks").get<int>();
    std::set<std::string> keys;
    for (const auto& row : file.at("places")) {
        PlaceDef place;
        place.key = row.at("key").get<std::string>();
        place.name = row.at("name").get<std::string>();
        const auto kind = place_kind(row.at("kind").get<std::string>());
        const auto faction = place_faction(row.value("faction", std::string("none")));
        if (!kind || !faction || !keys.insert(place.key).second) {
            error = "places.json: " + place.key + ": unknown kind or faction, or repeated key";
            return false;
        }
        place.kind = *kind;
        place.faction = *faction;
        place.race_id = row.value("race_id", std::uint8_t{0});
        if (row.contains("plan")) {
            place.plan = shelf.get(row["plan"].get<std::string>(), row.value("style", std::string()));
            if (!place.plan) return false;
            place.x = row.at("x").get<std::int32_t>();
            place.y = row.at("y").get<std::int32_t>();
            place.region_id = row.value("region", std::uint32_t{0});
        } else if (*kind != PoiKind::start_location) {
            error = "places.json: " + place.key + " has no plan";
            return false;
        }
        out.places.push_back(std::move(place));
    }
    return true;
}

void parse_zones(const json& file, Places& out) {
    for (const auto& row : file.at("zones")) {
        ZoneRegions zone;
        zone.zone_id = row.at("zone_id").get<std::uint32_t>();
        zone.min_level = row.at("min_level").get<std::uint8_t>();
        zone.max_level = row.at("max_level").get<std::uint8_t>();
        zone.race_id = row.value("race_id", std::uint8_t{0});
        const auto kind = row.at("kind").get<std::string>();
        if (kind == "starter") zone.home = PoiKind::start_location;
        if (kind == "capital") zone.home = PoiKind::capital;
        zone.regions = row.value("regions", std::vector<std::uint32_t>{});
        out.zones.push_back(std::move(zone));
    }
}

}  // namespace

json apply_style(const json& plan, const json& style) {
    if (plan.is_string()) return styled(plan.get<std::string>(), style);
    json out = plan;
    if (plan.is_structured()) {
        for (auto& [key, value] : out.items()) {
            // The rows are a drawing: a brace there is a character of the legend.
            if (key != "rows") value = apply_style(value, style);
        }
    }
    return out;
}

std::optional<WorldSources> load_world_sources(const std::filesystem::path& shared_data,
                                               const std::filesystem::path& server_data, std::string& error) {
    const auto terrain = read_json_file(shared_data / "terrain.json", error);
    if (!terrain) return std::nullopt;
    const auto objects = read_json_file(shared_data / "world_objects.json", error);
    if (!objects) return std::nullopt;
    const auto characters = read_json_file(shared_data / "characters.json", error);
    if (!characters) return std::nullopt;
    const auto folder = server_data / "s22_worldgen";
    const auto settings = read_json_file(folder / "worldgen.json", error);
    if (!settings) return std::nullopt;
    const auto places = read_json_file(folder / "places.json", error);
    if (!places) return std::nullopt;
    const auto zones = read_json_file(server_data / "s17_zones" / "zones.json", error);
    if (!zones) return std::nullopt;

    auto data = load_worldgen_data(*terrain, *objects, *characters, *settings, error);
    if (!data) return std::nullopt;
    const auto atlas = read_json_file(folder / "atlas.json", error);
    if (!atlas) return std::nullopt;
    data->atlas = load_atlas(*atlas, *zones, error);
    if (!data->atlas) return std::nullopt;
    const auto roads = read_json_file(folder / "roads.json", error);
    if (!roads) return std::nullopt;
    WorldSources out;
    out.data = std::move(*data);
    ObjectTypes types;
    if (!load_object_types(*objects, types, error)) return std::nullopt;
    try {
        const json styles = places->value("styles", json::object());
        PlanShelf shelf(folder / "structures", out.data.terrain, types, styles, error);
        if (!parse_places(*places, shelf, out.places, error)) return std::nullopt;
        parse_zones(*zones, out.places);
        for (const auto& row : roads->at("roads")) {
            Road road;
            const auto numbers = row.at("points").get<std::vector<float>>();
            for (std::size_t i = 0; i + 1 < numbers.size(); i += 2) road.points.emplace_back(numbers[i], numbers[i + 1]);
            out.places.roads.push_back(std::move(road));
        }
    } catch (const json::exception& e) {
        error = std::string("places: ") + e.what();
        return std::nullopt;
    }
    return out;
}

}  // namespace tf::worldgen
