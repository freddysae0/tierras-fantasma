#include "game/systems/s25_dungeons/dungeon_data.hpp"

#include "game/core/contracts/s25_dungeons.hpp"

#include <algorithm>
#include <cmath>
#include <deque>
#include <limits>
#include <set>

namespace tf::s25 {

namespace {

constexpr const char* kStartMark = "start";
constexpr int kChunkTiles = 64;

// UTF-8 characters of a row, like the blueprint reader: one per corner.
std::vector<std::string> characters(const std::string& text) {
    std::vector<std::string> out;
    for (const char c : text) {
        if ((static_cast<unsigned char>(c) & 0xC0) == 0x80 && !out.empty()) out.back() += c;
        else out.emplace_back(1, c);
    }
    return out;
}

CreatureSpot parse_spot(const nlohmann::json& json) {
    CreatureSpot spot;
    spot.entry = json.at("entry").get<std::uint32_t>();
    spot.mark = json.at("mark").get<std::string>();
    spot.level = json.value("level", std::uint8_t{0});
    return spot;
}

// The corners of each door are the letters of the legend that name it.
void read_doors(const nlohmann::json& json, Dungeon& out) {
    std::map<std::string, std::string> door_of_letter;
    for (const auto& [letter, symbol] : json.at("legend").items()) {
        if (symbol.contains("door")) door_of_letter[letter] = symbol["door"].get<std::string>();
    }
    if (json.contains("doors")) {
        for (const auto& [name, item] : json["doors"].items()) {
            Door door;
            door.closed_terrain = item.at("closed").get<std::string>();
            door.starts_closed = item.value("starts_closed", true);
            out.doors[name] = std::move(door);
        }
    }
    int y = 0;
    for (const auto& row : json.at("rows")) {
        int x = 0;
        for (const auto& letter : characters(row.get<std::string>())) {
            if (auto it = door_of_letter.find(letter); it != door_of_letter.end()) out.doors[it->second].corners.emplace_back(x, y);
            ++x;
        }
        ++y;
    }
}

std::string check(const Dungeon& d) {
    if (d.id < 1 || d.id > kMaxDungeonId) return "id must be 1 to " + std::to_string(kMaxDungeonId);
    if (d.name.empty()) return "it has no name";
    if (d.zone_id == 0) return "it has no zone_id";
    if (d.min_level < 1 || d.max_level < d.min_level) return "min_level and max_level are not a range";
    if (d.entrances[1].empty() && d.entrances[2].empty()) return "it has no entrances";
    if (d.bosses.empty()) return "it has no bosses";
    if (d.doors.size() > 32) return "more than 32 doors";
    for (const auto& [name, door] : d.doors) {
        if (door.corners.empty()) return "door \"" + name + "\" is not in the drawing";
        if (door.closed_terrain.empty()) return "door \"" + name + "\" is not in \"doors\"";
    }
    for (const auto& boss : d.bosses) {
        if (boss.seals.empty()) return "the boss at \"" + boss.spot.mark + "\" has no seals: nothing closes its room";
        for (const auto* list : {&boss.opens, &boss.seals}) {
            for (const auto& door : *list) {
                if (!d.doors.contains(door)) return "door \"" + door + "\" does not exist";
            }
        }
    }
    return {};
}

}  // namespace

DoorSet Dungeon::door_bit(const std::string& door) const {
    const auto it = doors.find(door);
    if (it == doors.end()) return 0;
    return DoorSet{1} << static_cast<unsigned>(std::distance(doors.begin(), it));
}

DoorSet Dungeon::bits(const std::vector<std::string>& names) const {
    DoorSet out = 0;
    for (const auto& door : names) out |= door_bit(door);
    return out;
}

DoorSet Dungeon::closed_at_start() const {
    DoorSet out = 0;
    for (const auto& [door_name, door] : doors) {
        if (door.starts_closed) out |= door_bit(door_name);
    }
    return out;
}

const GroupSizeRules::Scale& GroupSizeRules::of_rank(std::uint8_t rank) const {
    switch (rank) {
        case 1:
        case 2: return elite;
        case 3: return boss;
        default: return normal;
    }
}

std::optional<Dungeon> parse_dungeon(const std::string& key, const nlohmann::json& json, std::string& error) {
    Dungeon out;
    out.key = key;
    try {
        out.id = json.at("id").get<std::uint32_t>();
        out.name = json.at("name").get<std::string>();
        out.description = json.at("description").get<std::string>();
        out.min_level = json.at("min_level").get<std::uint8_t>();
        out.max_level = json.at("max_level").get<std::uint8_t>();
        out.zone_id = json.at("zone_id").get<std::uint32_t>();
        const auto& entrances = json.at("entrances");
        out.entrances[static_cast<std::size_t>(Faction::seal)] = entrances.value("seal", std::string());
        out.entrances[static_cast<std::size_t>(Faction::veil)] = entrances.value("veil", std::string());
        if (json.contains("packs")) {
            for (const auto& item : json["packs"]) {
                Pack pack;
                for (const auto& creature : item.at("creatures")) pack.creatures.push_back(parse_spot(creature));
                out.packs.push_back(std::move(pack));
            }
        }
        for (const auto& item : json.at("bosses")) {
            Boss boss;
            boss.spot = parse_spot(item);
            boss.opens = item.value("opens", std::vector<std::string>());
            boss.seals = item.value("seals", std::vector<std::string>());
            boss.checkpoint = item.value("checkpoint", std::string());
            out.bosses.push_back(std::move(boss));
        }
        read_doors(json, out);
    } catch (const nlohmann::json::exception& e) {
        error = key + ": " + e.what();
        return std::nullopt;
    }
    if (const auto problem = check(out); !problem.empty()) {
        error = key + ": " + problem;
        return std::nullopt;
    }
    return out;
}

std::optional<GroupSizeRules> parse_group_size(const nlohmann::json& json, std::string& error) {
    GroupSizeRules out;
    try {
        for (const auto& [name, scale] : {std::pair{"normal", &out.normal}, {"elite", &out.elite}, {"boss", &out.boss}}) {
            json.at(name).at("health").get_to(scale->health);
            json.at(name).at("damage").get_to(scale->damage);
            for (const auto* list : {&scale->health, &scale->damage}) {
                if (std::any_of(list->begin(), list->end(), [](float v) { return v <= 0.0f; })) {
                    error = std::string("group_size: ") + name + " has a multiplier that is not above 0";
                    return std::nullopt;
                }
            }
        }
        json.at("mechanics").get_to(out.mechanics);
        if (std::any_of(out.mechanics.begin(), out.mechanics.end(), [](float v) { return v <= 0.0f; })) {
            error = "group_size: mechanics has a multiplier that is not above 0";
            return std::nullopt;
        }
    } catch (const nlohmann::json::exception& e) {
        error = std::string("group_size: ") + e.what();
        return std::nullopt;
    }
    return out;
}

// --------------------------------------------------------------- reach ---

Reach::Reach(const ITerrain& terrain, std::uint32_t map_id, const Position& from) : map_id_(map_id) {
    const StaticMap* map = terrain.static_map(map_id);
    if (!map) return;
    width_ = map->width_chunks * kChunkTiles;
    height_ = map->height_chunks * kChunkTiles;
    reached_.assign(static_cast<std::size_t>(width_) * static_cast<std::size_t>(height_), false);
    std::deque<std::pair<int, int>> pending;
    const auto visit = [&](int x, int y) {
        if (x < 0 || y < 0 || x >= width_ || y >= height_) return;
        const auto index = static_cast<std::size_t>(y) * static_cast<std::size_t>(width_) + static_cast<std::size_t>(x);
        if (reached_[index] || !terrain.is_walkable(map_id_, static_cast<float>(x) + 0.5f, static_cast<float>(y) + 0.5f)) return;
        reached_[index] = true;
        pending.emplace_back(x, y);
    };
    visit(static_cast<int>(std::floor(from.x)), static_cast<int>(std::floor(from.y)));
    while (!pending.empty()) {
        const auto [x, y] = pending.front();
        pending.pop_front();
        visit(x + 1, y);
        visit(x - 1, y);
        visit(x, y + 1);
        visit(x, y - 1);
    }
}

bool Reach::contains(float x, float y) const {
    if (x < 0.0f || y < 0.0f || x >= static_cast<float>(width_) || y >= static_cast<float>(height_)) return false;
    return reached_[static_cast<std::size_t>(y) * static_cast<std::size_t>(width_) + static_cast<std::size_t>(x)];
}

std::optional<Position> Reach::nearest(float x, float y) const {
    std::optional<Position> best;
    float best_d = std::numeric_limits<float>::max();
    for (int ty = 0; ty < height_; ++ty) {
        for (int tx = 0; tx < width_; ++tx) {
            const float cx = static_cast<float>(tx) + 0.5f, cy = static_cast<float>(ty) + 0.5f;
            const float d = std::hypot(cx - x, cy - y);
            if (d >= best_d || !contains(cx, cy)) continue;
            best_d = d;
            best = Position{map_id_, cx, cy, Facing::south};
        }
    }
    return best;
}

// -------------------------------------------------------------- floors ---

std::shared_ptr<const StaticMap> Floors::with_closed(ITerrain& terrain, const Dungeon& dungeon, DoorSet closed) {
    if (closed == 0) return open_;
    auto& variant = variants_[closed];
    if (!variant) {
        std::vector<CornerPaint> paint;
        for (const auto& [name, door] : dungeon.doors) {
            if ((closed & dungeon.door_bit(name)) == 0) continue;
            for (const auto& [x, y] : door.corners) paint.push_back({x, y, door.closed_terrain});
        }
        variant = terrain.repaint_static_map(*open_, paint);
    }
    return variant;
}

namespace {

// kLastInstanceMap belongs to no dungeon: the floor is tried out there.
class TrialMap {
public:
    TrialMap(ITerrain& terrain, std::shared_ptr<const StaticMap> map) : terrain_(terrain) {
        added_ = terrain_.add_static_map(kLastInstanceMap, std::move(map));
    }
    ~TrialMap() {
        if (added_) terrain_.remove_static_map(kLastInstanceMap);
    }
    TrialMap(const TrialMap&) = delete;
    TrialMap& operator=(const TrialMap&) = delete;
    bool added() const { return added_; }

private:
    ITerrain& terrain_;
    bool added_ = false;
};

}  // namespace

std::optional<Floors> Floors::load(ITerrain& terrain, const Dungeon& dungeon, const std::string& data_path, std::string& error) {
    Floors floors;
    const auto fail = [&](const std::string& reason) {
        error = dungeon.key + ": " + reason;
        return std::nullopt;
    };
    floors.open_ = terrain.load_static_map(data_path, error);
    if (!floors.open_) return std::nullopt;
    for (const auto& [name, door] : dungeon.doors) {
        if (!floors.with_closed(terrain, dungeon, dungeon.door_bit(name))) return fail("door \"" + name + "\": unknown terrain");
    }
    const TrialMap trial(terrain, floors.open_);
    if (!trial.added()) return fail("the map cannot be added");

    // Every mark in use exists and can be stood on.
    std::set<std::string> used{kStartMark};
    for (const auto& pack : dungeon.packs) {
        for (const auto& creature : pack.creatures) used.insert(creature.mark);
    }
    for (const auto& boss : dungeon.bosses) {
        used.insert(boss.spot.mark);
        if (!boss.checkpoint.empty()) used.insert(boss.checkpoint);
    }
    const auto at = [&](const std::string& mark) { return *terrain.mark("", mark, kLastInstanceMap); };
    for (const auto& mark : used) {
        const auto position = terrain.mark("", mark, kLastInstanceMap);
        if (!position) return fail("mark \"" + mark + "\" is not in the drawing");
        if (!terrain.is_walkable(kLastInstanceMap, position->x, position->y)) return fail("mark \"" + mark + "\" is not on walkable ground");
    }

    const auto reach_from = [&](const std::string& mark, DoorSet closed) {
        terrain.replace_static_map(kLastInstanceMap, floors.with_closed(terrain, dungeon, closed));
        return Reach(terrain, kLastInstanceMap, at(mark));
    };
    const auto reaches = [&](const Reach& reach, const std::string& mark) { return reach.contains(at(mark).x, at(mark).y); };

    // Played in some order of bosses, nothing is left out of reach.
    DoorSet closed = dungeon.closed_at_start();
    std::set<std::string> dead;
    for (bool progress = true; progress;) {
        progress = false;
        const Reach reach = reach_from(kStartMark, closed);
        for (const auto& boss : dungeon.bosses) {
            if (dead.contains(boss.spot.mark) || !reaches(reach, boss.spot.mark)) continue;
            dead.insert(boss.spot.mark);
            closed &= ~dungeon.bits(boss.opens);
            progress = true;
        }
    }
    const Reach finally = reach_from(kStartMark, closed);
    for (const auto& mark : used) {
        if (!reaches(finally, mark)) return fail("\"" + mark + "\" cannot be reached from the start");
    }

    // With its seals closed and all the rest open, nobody gets into a boss room.
    for (const auto& boss : dungeon.bosses) {
        const DoorSet sealed = dungeon.bits(boss.seals);
        if (reaches(reach_from(kStartMark, sealed), boss.spot.mark)) {
            return fail("the seals of \"" + boss.spot.mark + "\" do not close its room");
        }
        for (const auto& other : dungeon.bosses) {
            if (&other == &boss || other.checkpoint.empty()) continue;
            if (reaches(reach_from(other.checkpoint, sealed), boss.spot.mark)) {
                return fail("the checkpoint \"" + other.checkpoint + "\" is inside the room of \"" + boss.spot.mark + "\"");
            }
        }
    }
    return floors;
}

}  // namespace tf::s25
