// The fight of a boss as data (docs/sistemas/08-criaturas-y-pnj.md, "Guiones de
// jefe"). One file per boss in server/data/s08_creatures/scripts/<key>.json;
// the README of that folder is the reference for whoever writes them.
//
// parse_script() checks everything it can without a world (unknown fields too:
// a typo must never become a mechanic that silently does nothing) and says
// where each problem is: "script nao_capitan: phases[1].timers[0].radius: ...".
#pragma once

#include "common/opcodes.hpp"
#include "game/core/game_events.hpp"

#include <nlohmann/json.hpp>

#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <vector>

namespace tf::s08 {

// Whom a creature aims a spell at (templates and scripts).
enum class SpellTarget : std::uint8_t { victim, random, farthest, self, lowest_ally };
std::optional<SpellTarget> parse_spell_target(const std::string& code);

namespace script {

// A place of the fight, resolved when the action runs.
struct Place {
    enum class From : std::uint8_t { boss, home, victim, random_player, farthest_player, each_player, mark, absolute };
    From from = From::boss;
    std::string place, mark;               // From::mark
    float x = 0.0f, y = 0.0f;              // From::absolute
    float dx = 0.0f, dy = 0.0f;            // then this much away...
    float distance = 0.0f, angle = 0.0f;   // ...and this much in that direction (radians)
    float scatter = 0.0f;                  // ...and at random up to this far
    std::uint8_t count = 1;                // several: at random, or in a circle of `distance`
};

// A direction, resolved when the action runs. Radians: 0 = east, grows southwards.
struct Angle {
    enum class To : std::uint8_t { fixed, victim, random_player, random };
    To to = To::fixed;
    float offset = 0.0f;  // the direction itself, or what is added to it
};

struct Hit {
    std::uint32_t damage_min = 0, damage_max = 0;
    float damage_pct = 0.0f;      // % of the victim's maximum health
    DamageSchool school = DamageSchool::physical;
    std::uint32_t spell_id = 0;   // whose name and icon the damage carries
    std::uint32_t aura = 0;       // put on whoever is hit
    float knockback = 0.0f;       // tiles, away from the centre of the area
    bool harms() const { return damage_max > 0 || damage_pct > 0 || aura != 0 || knockback > 0; }
};

struct Push {
    enum class Way : std::uint8_t { direction, away, toward };
    Way way = Way::direction;
    float speed = 0.0f;  // tiles per second
    Angle direction;     // Way::direction
};

// `zone` and `push`: an announced area, the same area several times (sweep) or both.
struct Zone {
    std::optional<GroundShape> shape;  // none = everybody in the fight; nothing is drawn
    GroundStyle style = GroundStyle::GROUND_DANGER;
    std::vector<Place> at;
    float size_a = 0.0f, size_b = 0.0f;  // like SMSG_GROUND_ZONE
    Angle angle;
    std::uint8_t arms = 1;               // copies around the same centre (hands of a clock)
    std::uint32_t warn_ms = 1500, active_ms = 0, tick_ms = 1000;
    bool until_reset = false;            // stays until the fight ends
    bool safe = false;                   // hits everybody who is NOT inside
    Hit hit;
    std::optional<Push> push;
    // Sweep: the same area `steps` times, one every step_ms, each one moved.
    std::uint32_t steps = 1, step_ms = 0;
    float step_angle = 0.0f, step_dx = 0.0f, step_dy = 0.0f, step_grow = 0.0f;
};

// `hazard_map`: drawings of tiles, one after the other.
struct HazardMap {
    enum class Mode : std::uint8_t { once, loop, ping_pong };
    struct Tile { int x = 0, y = 0; };       // from the top left corner of the drawing
    std::vector<std::vector<Tile>> frames;
    int width = 0, height = 0;
    bool centred = true;                     // `at` is the centre of the drawing, or its top left tile
    Mode mode = Mode::once;
    std::uint32_t step_ms = 0;
    std::uint32_t times = 0;                 // whole rounds of loop and ping_pong; 0 = no end
};

enum class ActionType : std::uint8_t {
    cast, summon, say, zone, push, shield_until_dead, set_phase, enrage, hazard_map,
};

struct Action {
    ActionType type = ActionType::say;
    std::string where;              // "phases[0].timers[1].actions[0]": for the logs
    std::uint32_t delay_ms = 0;     // after its trigger
    bool keep = false;              // survives a change of phase
    // cast
    std::uint32_t spell_id = 0;
    SpellTarget target = SpellTarget::victim;
    std::uint32_t wait_ms = 3000;
    // summon
    std::uint32_t entry = 0;
    std::uint8_t level = 0;
    std::uint32_t max_alive = 0;    // of its group; 0 = no limit
    std::string group;              // summon, shield_until_dead
    // say
    std::string text;
    bool yell = true;
    // zone, push, hazard_map (timing and hit), summon (at)
    Zone zone;
    HazardMap hazard;
    // shield_until_dead, enrage
    float damage_taken_pct = 0.0f;  // what still gets through the shield
    float damage_pct = 0.0f, haste_pct = 0.0f;
    std::uint32_t aura = 0;         // shown on the boss while it lasts
    // set_phase
    std::size_t phase = 0;
};

struct Timer {
    std::uint32_t at_ms = 0;     // since the phase (or the fight) started
    std::uint32_t every_ms = 0;  // 0 = once
    std::uint32_t times = 0;     // with every_ms; 0 = no limit
    std::vector<Action> actions;
};

enum class Movement : std::uint8_t { chase, stay, home };

struct Phase {
    std::string id;
    std::uint8_t health_below_pct = 0;  // 0 = not reached by health
    std::uint32_t duration_ms = 0;      // 0 = no limit
    std::size_t next = 0;               // when duration_ms is over
    Movement movement = Movement::chase;
    std::vector<Action> on_enter;
    std::vector<Timer> timers;
};

}  // namespace script

struct BossScript {
    std::string key;
    std::string place;           // whose marks the fight uses on the continent ("poi_20_ruinas")
    float arena_radius = 25.0f;  // tiles around the boss's home: who takes part
    std::vector<script::Action> on_start;
    std::vector<std::string> on_death, on_reset;  // only words
    std::vector<script::Timer> timers;            // all the fight long
    std::vector<script::Phase> phases;            // at least one; it starts in the first

    const script::Phase* phase(const std::string& id) const;
};

// What the script may refer to. An empty function accepts everything.
struct ScriptReferences {
    std::function<bool(std::uint32_t entry)> creature;
    std::function<bool(std::uint32_t spell_id)> spell;
};

// nullopt and at least one error if the file is not valid.
std::optional<BossScript> parse_script(const std::string& key, const nlohmann::json& data,
                                       const ScriptReferences& references, std::vector<std::string>& errors);

}  // namespace tf::s08
