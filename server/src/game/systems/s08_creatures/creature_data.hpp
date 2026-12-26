// Content of system 08 (docs/sistemas/08-criaturas-y-pnj.md), read from
// server/data/s08_creatures/*.json: the equivalent of world.creature_template,
// creature_rank_modifier, creature_class_level_stats (damage), gossip_menu and
// the spawn tables of the WoW emulators.
//
// load() validates everything (R1) and reports each problem with the entry
// that causes it; the system refuses to start if there is any.
#pragma once

#include "common/opcodes.hpp"
#include "game/core/contracts/s08_creatures.hpp"
#include "game/core/contracts/s22_terrain.hpp"
#include "game/core/game_events.hpp"
#include "game/systems/s08_creatures/boss_script.hpp"

#include <nlohmann/json.hpp>

#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace tf {
class ContentStore;
}

namespace tf::s08 {

enum class AiType : std::uint8_t { passive, defensive, aggressive };
enum class MovementType : std::uint8_t { idle, wander, patrol };  // patrol: only from its spawn

// A spell that a creature casts while it fights (creature_template.spells).
struct CreatureSpell {
    std::uint32_t spell_id = 0;
    std::uint32_t cooldown_ms = 0;        // 0 = once per fight
    std::uint32_t initial_ms = 0;         // nothing of it before
    SpellTarget target = SpellTarget::victim;
    std::uint8_t below_health_pct = 100;  // only with less health than this (100 = always)
    std::string phase;                    // only in this phase of its script ("" = always)
};

// What the AI knows about a spell of 06.
struct SpellFacts {
    float range = 0.0f;   // 0 = no limit known
    float radius = 0.0f;  // of a blast that hurts around its caster
    bool on_enemy = false, on_self = false;
};

// One row of creature_template: the public part (CreatureInfo, what other
// systems read) plus what only the AI and the spawner use.
struct CreatureTemplate {
    CreatureInfo info;
    float health_mod = 1.0f, mana_mod = 0.0f, armor_mod = 1.0f, damage_mod = 1.0f;
    DamageSchool damage_school = DamageSchool::physical;
    std::uint32_t base_attack_ms = 2000;
    float speed_walk = 1.5f, speed_run = 3.6f;  // tiles per second
    AiType ai_type = AiType::aggressive;
    float aggro_radius_override = 0.0f;  // 0 = formula of 05 (decision 26)
    std::uint32_t assist_group = 0;
    float assist_radius = 3.0f;
    std::uint8_t flee_health_pct = 0;
    float preferred_range = 0.0f;
    float leash_radius = 25.0f;
    MovementType movement_type = MovementType::idle;
    float wander_radius = 0.0f;
    bool regen_health = true;
    std::uint32_t respawn_secs_override = 0;
    std::uint32_t vendor_entry = 0, trainer_id = 0;
    std::vector<CreatureSpell> spells;            // the first one that is ready goes first
    bool casts_from_afar = false;                 // preferred_range and spells for it: it fights from there
    bool keep_distance = false;                   // steps back from whoever comes too close
    bool stationary = false;                      // never leaves its place
    std::optional<std::uint32_t> immune;          // immune_to bits; without it, the ones of its rank
    std::string script_key;                       // s08_creatures/scripts/<key>.json
    std::shared_ptr<const BossScript> script;

    bool is_guard() const { return has_extra_flag(info, CreatureFlagExtra::guard); }
    CreatureFactionCode faction_code() const { return static_cast<CreatureFactionCode>(info.template_faction); }
    // Whether it attacks whoever comes close (R9): guards and hostile creatures,
    // if their AI is aggressive. The AI and the client's colours both ask this.
    bool attacks_first() const {
        return ai_type == AiType::aggressive && (is_guard() || faction_code() == CreatureFactionCode::hostile);
    }
    CreatureDisposition disposition() const {
        if (ai_type == AiType::passive) return CreatureDisposition::CREATURE_PASSIVE;
        return attacks_first() ? CreatureDisposition::CREATURE_AGGRESSIVE : CreatureDisposition::CREATURE_DEFENSIVE;
    }
};

struct RankModifier {
    float health_mult = 1.0f, damage_mult = 1.0f, xp_mult = 1.0f;
    std::uint32_t respawn_min_secs = 240, respawn_max_secs = 240;
    std::uint32_t immune = 0;  // immune_to bits (R16)
};

struct GossipOption {
    std::uint8_t action = 0;  // GossipAction
    std::string text_key;
};

struct GossipMenu {
    std::string text_key;
    std::vector<GossipOption> options;
};

struct ServiceOption {
    NpcFlag flag = NpcFlag::none;
    GossipOption option;
};

// Where a spawn is anchored, one of:
//   place  one named place ("city_human"), at one of its marks if `mark` is set;
//   poi    every point of interest of a kind (optionally of one faction, at most
//          max_anchors of them), at that mark of each one if `mark` is set;
//   zone   every region of a zone (17), or only `regions` (rules);
//   point  one fixed point of a map.
struct SpawnAnchor {
    std::string place, mark;
    std::uint32_t zone = 0;
    std::vector<std::uint32_t> regions;  // empty = all the regions of the zone
    std::optional<PoiKind> poi;
    std::optional<Faction> faction;
    std::uint32_t max_anchors = 0;  // 0 = all
    std::uint32_t map_id = 0;
    float x = 0.0f, y = 0.0f;
};

// `patrol` of a fixed spawn, as written: the marks are looked up on the map later.
struct PatrolPlan {
    struct Point {
        std::string mark, place;     // a mark of a place (22); no place = the one of the anchor
        float dx = 0.0f, dy = 0.0f;  // or this far from the anchor
        std::uint32_t wait_ms = 0;
    };
    std::vector<Point> points;
    bool loop = true;                // false = back the way it came
};

struct FixedSpawn {  // creature_spawn_fixed
    std::uint32_t index = 0;  // position in the file: part of the stable spawn_id
    std::uint32_t entry = 0;
    SpawnAnchor anchor;
    float dx = 0.0f, dy = 0.0f;
    std::uint32_t respawn_secs = 0;
    PatrolPlan patrol;
};

struct WeightedEntry { std::uint32_t entry = 0; std::uint32_t weight = 1; };

struct SpawnRule {  // creature_spawn_rule
    std::uint32_t rule_id = 0;
    std::vector<WeightedEntry> entries;
    SpawnAnchor anchor;
    float min_distance = 0.0f, radius = 10.0f;
    bool own_ground = false;  // only where its place is the closest village where players start
    float start_clearance = 0.0f;  // away from every village where players start
    std::uint32_t attempts = 0;  // to find ground for each group; 0: what suits the rule
    std::uint32_t count_min = 1, count_max = 1;
    float density = 0.0f;  // zone anchors: groups per 10 000 tiles, instead of count
    std::uint32_t pack_min = 1, pack_max = 1;
    float pack_spread = 2.0f;
    std::int32_t level_offset = 0;
    std::uint32_t respawn_secs = 0;
    std::optional<MovementType> movement_type;
    std::optional<float> wander_radius;
};

struct ContentFiles {
    nlohmann::json templates;  // creature_templates.json
    nlohmann::json ranks;      // creature_ranks.json
    nlohmann::json damage;     // creature_damage.json
    nlohmann::json gossip;     // gossip_menus.json
    nlohmann::json spawns;     // creature_spawns.json
    nlohmann::json trainers;   // s06_spells/trainers.json: only to check trainer_id (R1)
    std::vector<nlohmann::json> spells = {};             // s06_spells/spells/*.json
    std::map<std::string, nlohmann::json> scripts = {};  // scripts/<key>.json
};

// Reads them all; false if one is missing or is not JSON (see content.errors()).
bool read_content_files(ContentStore& content, ContentFiles& files);

class CreatureData {
public:
    bool load(const ContentFiles& files, std::vector<std::string>& errors);

    const CreatureTemplate* find(std::uint32_t entry) const;
    const std::map<std::uint32_t, CreatureTemplate>& templates() const { return templates_; }
    const RankModifier& rank(std::uint8_t rank) const;
    // Base melee damage of a normal creature of this level (interpolated rows).
    std::pair<float, float> base_damage(std::uint8_t level) const;

    const GossipMenu* menu(std::uint32_t menu_id) const;
    const std::string& default_text_key() const { return default_text_key_; }
    const std::vector<ServiceOption>& service_options() const { return service_options_; }

    const SpellFacts* spell_facts(std::uint32_t spell_id) const;
    std::size_t script_count() const { return scripts_.size(); }

    const std::vector<FixedSpawn>& fixed_spawns() const { return fixed_; }
    const std::vector<SpawnRule>& rules() const { return rules_; }

    // Tests build data by hand.
    void add_template(CreatureTemplate t) { templates_[t.info.entry] = std::move(t); }

private:
    void check_trainers(const nlohmann::json& data, std::vector<std::string>& errors) const;
    // creature_abilities.cpp
    void load_spell_facts(const std::vector<nlohmann::json>& files);
    void load_scripts(const std::map<std::string, nlohmann::json>& files, std::vector<std::string>& errors);
    static void read_abilities(const nlohmann::json& row, CreatureTemplate& t, const std::string& at, std::vector<std::string>& errors);
    static std::uint32_t read_immunities(const nlohmann::json& list, const std::string& at, std::vector<std::string>& errors);
    static void read_patrol(const nlohmann::json& row, PatrolPlan& plan, std::string& problem);
    bool load_templates(const nlohmann::json& data, std::vector<std::string>& errors);
    bool load_ranks(const nlohmann::json& data, std::vector<std::string>& errors);
    bool load_damage(const nlohmann::json& data, std::vector<std::string>& errors);
    bool load_gossip(const nlohmann::json& data, std::vector<std::string>& errors);
    bool load_spawns(const nlohmann::json& data, std::vector<std::string>& errors);

    std::map<std::uint32_t, CreatureTemplate> templates_;
    std::map<std::uint8_t, RankModifier> ranks_;
    std::map<std::uint8_t, std::pair<float, float>> damage_rows_;
    std::map<std::uint32_t, GossipMenu> menus_;
    std::string default_text_key_ = "gossip.greeting.default";
    std::vector<ServiceOption> service_options_;
    std::vector<FixedSpawn> fixed_;
    std::vector<SpawnRule> rules_;
    std::map<std::uint32_t, SpellFacts> spell_facts_;
    std::map<std::string, std::shared_ptr<const BossScript>> scripts_;
};

// Text codes of the data files -> values (nullopt if unknown).
std::optional<NpcFlag> parse_npc_flag(const std::string& code);
std::optional<std::uint8_t> parse_gossip_action(const std::string& code);

}  // namespace tf::s08
