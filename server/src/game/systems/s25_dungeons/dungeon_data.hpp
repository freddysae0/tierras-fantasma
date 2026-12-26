// A dungeon as data (server/data/s25_dungeons/README.md): the blueprint of its
// floor, which system 22 reads, plus what lives there and which doors open.
#pragma once

#include "game/core/contracts/s22_terrain.hpp"
#include "game/core/entity.hpp"

#include <nlohmann/json.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace tf::s25 {

// Every dungeon has its own 1000 map ids (dungeon 3: 3000-3999). A map id is
// never used by two dungeons, so the client's cache of chunks, kept in a folder
// per map id, cannot mix them.
constexpr std::uint32_t kMapsPerDungeon = 1000;
constexpr std::uint32_t kMaxDungeonId = 64;
constexpr std::size_t kMaxGroup = 5;

struct CreatureSpot {
    std::uint32_t entry = 0;
    std::string mark;
    std::uint8_t level = 0;  // 0 = from the template
};

struct Pack {
    std::vector<CreatureSpot> creatures;  // they fight together
};

struct Boss {
    CreatureSpot spot;
    std::vector<std::string> opens;  // doors that open for good when it dies
    std::vector<std::string> seals;  // doors of its room, closed while it fights
    std::string checkpoint;          // mark where the dead come back once it is dead; empty = no change
};

struct Door {
    std::vector<std::pair<int, int>> corners;
    std::string closed_terrain;
    bool starts_closed = true;
};

using DoorSet = std::uint32_t;  // bit i = the i-th door (by name) is closed

struct Dungeon {
    std::uint32_t id = 0;
    std::string key;  // file name
    std::string name, description;
    std::uint8_t min_level = 1, max_level = 1;
    std::uint32_t zone_id = 0;
    std::array<std::string, 3> entrances;  // place key by Faction; empty = that faction cannot enter
    std::vector<Pack> packs;
    std::vector<Boss> bosses;
    std::map<std::string, Door> doors;

    DoorSet door_bit(const std::string& door) const;
    DoorSet bits(const std::vector<std::string>& names) const;
    DoorSet closed_at_start() const;
};

// Multipliers for 1 to 5 players (server/data/s25_dungeons/rules/group_size.json).
struct GroupSizeRules {
    struct Scale {
        std::array<float, kMaxGroup> health{}, damage{};
    };
    Scale normal, elite, boss;
    std::array<float, kMaxGroup> mechanics{};  // damage given as a % of the health, instead of Scale::damage

    // By CreatureInfo::rank; players outside 1-5 are brought into it.
    const Scale& of_rank(std::uint8_t rank) const;
};

// nullopt and `error` if something is missing or does not fit together.
std::optional<Dungeon> parse_dungeon(const std::string& key, const nlohmann::json& json, std::string& error);
std::optional<GroupSizeRules> parse_group_size(const nlohmann::json& json, std::string& error);

// The floor of a dungeon for each set of closed doors, shared by all its copies.
class Floors {
public:
    // Reads the blueprint and checks that the dungeon can be played from start
    // to end: every mark exists and can be stood on, everything can be reached
    // in some order of bosses, and the doors of each boss do close its room.
    static std::optional<Floors> load(ITerrain& terrain, const Dungeon& dungeon, const std::string& data_path,
                                      std::string& error);

    std::shared_ptr<const StaticMap> with_closed(ITerrain& terrain, const Dungeon& dungeon, DoorSet closed);

private:
    std::shared_ptr<const StaticMap> open_;
    std::map<DoorSet, std::shared_ptr<const StaticMap>> variants_;
};

// Tiles that can be walked to from a position, without going out of its map.
class Reach {
public:
    Reach(const ITerrain& terrain, std::uint32_t map_id, const Position& from);
    bool contains(float x, float y) const;
    // The centre of the closest reached tile that has room around it.
    std::optional<Position> nearest(float x, float y) const;

private:
    std::uint32_t map_id_;
    int width_ = 0, height_ = 0;  // tiles
    std::vector<bool> reached_;
};

}  // namespace tf::s25
