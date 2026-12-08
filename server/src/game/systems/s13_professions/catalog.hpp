// Content of system 13 (docs/sistemas/13-profesiones-y-fabricacion.md, "Datos"),
// read from server/data/s13_professions/*.json: professions and their ranks,
// recipes, gathering node types and where they spawn, trainers, crafting
// stations and race/class modifiers. Read-only after loading.
#pragma once

#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

namespace tf::s13 {

enum class ProfessionKind : std::uint8_t { gathering, crafting, secondary };

struct RankInfo {
    std::uint8_t rank = 0;  // 1..4
    std::string name_key;
    std::uint16_t max_skill = 0;
    std::uint8_t min_level_crafting = 1;   // crafting professions
    std::uint8_t min_level_gathering = 1;  // gathering and secondary
    std::uint16_t min_skill_to_learn = 0;
    std::uint32_t cost = 0;  // copper
};

struct ProfessionInfo {
    std::uint32_t id = 0;
    std::string name_key;
    ProfessionKind kind = ProfessionKind::crafting;
    std::uint8_t min_game_version = 1;
    std::uint32_t tool_item = 0;   // required tool (0 = none)
    std::uint32_t speed_item = 0;  // optional tool that shortens the cast (herbalist's sickle)

    bool primary() const { return kind != ProfessionKind::secondary; }
};

struct Reagent {
    std::uint32_t item_id = 0;
    std::uint32_t count = 0;
};

enum class RecipeSource : std::uint8_t { start, trainer, item };

struct RecipeInfo {
    std::uint32_t id = 0;
    std::uint32_t profession_id = 0;
    std::string name_key;
    std::uint8_t level = 1;  // content level (04 gives crafting XP with it)
    std::uint16_t skill_required = 1;
    std::uint16_t skill_yellow = 0, skill_green = 0, skill_grey = 0;
    std::uint32_t result_item = 0;
    std::uint32_t result_min = 1, result_max = 1;
    std::uint32_t cast_ms = 3000;
    std::uint8_t base_success_pct = 75;
    std::uint32_t tool_item = 0;  // 0 = none
    std::string station;          // "" = none; else FORGE, ANVIL, ALEMBIC...
    RecipeSource source = RecipeSource::start;
    std::uint32_t trainer_cost = 0;
    std::uint8_t min_game_version = 1;
    bool battle_supply = false;   // the result is a breach supply (18 consumes it)
    std::vector<Reagent> reagents;
};

struct NodeLoot {
    std::uint32_t item_id = 0;
    std::uint32_t min = 1, max = 1;
    std::uint8_t chance_pct = 100;
};

struct NodeTypeInfo {
    std::uint32_t id = 0;
    std::string name;  // shown on the game object (Spanish, data)
    std::uint32_t profession_id = 0;
    std::uint8_t level = 1;  // content level (04 gives gathering XP with it)
    std::uint16_t required_skill = 1;
    std::uint16_t skill_yellow = 0, skill_green = 0, skill_grey = 0;
    std::uint32_t vigor_cost = 1;
    std::uint32_t cast_ms = 3000;
    std::uint8_t charges_min = 1, charges_max = 1;
    std::uint32_t respawn_seconds = 300;
    std::vector<NodeLoot> loot;
};

// Fixed spawn area: `count` nodes inside a circle (used when there is no
// terrain with regions).
struct SpawnArea {
    std::uint32_t map_id = 0;
    float x = 0, y = 0, radius = 0;
    std::uint32_t count = 0;
    std::vector<std::uint32_t> node_types;
};

// Per region of the generated world (ITerrain::regions): which node types
// appear up to a region level.
struct RegionSpawnRule {
    std::uint8_t max_region_level = 60;
    std::vector<std::uint32_t> node_types;
};

struct SpawnRules {
    std::uint64_t seed = 0;  // used when there is no ITerrain
    std::vector<std::uint32_t> maps;
    std::uint32_t per_region = 0;
    float region_radius = 10.0f;
    std::vector<RegionSpawnRule> region_rules;
    std::vector<SpawnArea> areas;
};

struct TrainerInfo {
    std::uint32_t creature_entry = 0;
    std::uint32_t profession_id = 0;
    std::uint8_t max_rank = 4;
};

struct StationPoint {
    std::string station;
    std::uint32_t map_id = 0;
    float x = 0, y = 0;
};

enum class ModifierKind : std::uint8_t { craft_success_pts, extra_yield_pct, cast_speed_pct };

struct Modifier {
    std::uint8_t race_id = 0;   // 0 = any race
    std::uint8_t class_id = 0;  // 0 = any class
    std::uint32_t profession_id = 0;  // 0 = every profession of `kind_filter`
    std::optional<ProfessionKind> kind_filter;
    ModifierKind kind = ModifierKind::craft_success_pts;
    std::int32_t value = 0;
};

class Catalog {
public:
    // Parses the JSON documents; returns the problems found (empty = ok).
    std::vector<std::string> load(const nlohmann::json& professions, const nlohmann::json& recipes,
                                  const nlohmann::json& nodes, const nlohmann::json& world_points);

    const ProfessionInfo* profession(std::uint32_t id) const;
    const RankInfo* rank(std::uint8_t rank) const;
    const RecipeInfo* recipe(std::uint32_t id) const;
    const NodeTypeInfo* node_type(std::uint32_t id) const;
    const TrainerInfo* trainer(std::uint32_t creature_entry, std::uint32_t profession_id) const;

    const std::map<std::uint32_t, RecipeInfo>& recipes() const { return recipes_; }
    const SpawnRules& spawns() const { return spawns_; }
    const std::vector<StationPoint>& stations() const { return stations_; }
    float capital_station_radius() const { return capital_station_radius_; }
    const std::vector<std::string>& capital_stations() const { return capital_stations_; }
    std::uint8_t max_rank() const { return static_cast<std::uint8_t>(ranks_.size()); }

    // Sum of the modifiers of `kind` that apply to this race, class and profession.
    std::int32_t modifier(ModifierKind kind, std::uint8_t race_id, std::uint8_t class_id,
                          const ProfessionInfo& profession) const;

private:
    std::map<std::uint32_t, ProfessionInfo> professions_;
    std::vector<RankInfo> ranks_;  // index = rank - 1
    std::map<std::uint32_t, RecipeInfo> recipes_;
    std::map<std::uint32_t, NodeTypeInfo> node_types_;
    std::vector<TrainerInfo> trainers_;
    std::vector<StationPoint> stations_;
    std::vector<std::string> capital_stations_;
    float capital_station_radius_ = 0.0f;
    std::vector<Modifier> modifiers_;
    SpawnRules spawns_;
};

}  // namespace tf::s13
