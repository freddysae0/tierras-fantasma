// The creatures of the world (docs/sistemas/08-criaturas-y-pnj.md): the
// ICreatures service, split in four files so each reads on its own:
//
//   creatures.cpp     spawning, spawn points (fixed and seeded), respawn
//                     timers (persisted for rares and bosses), corpses
//   creature_spells.cpp  which spell, at whom and when (R14)
//   creature_ai.cpp   the state machine of every creature: idle/wander ->
//                     combat (chase) -> flee -> evade (back home, healed)
//   gossip.cpp        talking to NPCs (R18) and CMSG_CREATURE_QUERY
//
// Like Creature + CreatureAI + ObjectMgr in the WoW emulators, but each
// creature's AI state lives in a component (CreatureState) of the Creature.
#pragma once

#include "common/opcodes.hpp"
#include "game/core/contracts/s08_creatures.hpp"
#include "game/core/game_events.hpp"
#include "game/systems/s08_creatures/boss_fights.hpp"
#include "game/systems/s08_creatures/creature_data.hpp"
#include "game/systems/s08_creatures/pathfinder.hpp"

#include <chrono>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <queue>
#include <random>
#include <tuple>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace tf {
class World;
class Session;
struct Packet;
}  // namespace tf

namespace tf::s08 {

struct Settings {
    std::uint32_t corpse_ms = 300'000;        // R22: 5 minutes
    std::uint32_t looted_corpse_ms = 60'000;  // R22: 1 minute once looted
    std::uint32_t aggro_check_ms = 250;       // R24
    std::uint32_t sleep_check_ms = 1'000;
    float sleep_radius = 40.0f;               // R25: no player this close -> no AI
    float melee_reach = 0.8f;                 // 05, decision 3
    float interact_range = 4.0f;              // R18
    float gossip_close_range = 6.0f;          // R18
    std::uint32_t no_progress_ms = 10'000;    // R11
    std::uint32_t flee_ms = 6'000;            // R13
    float evade_speed_mult = 1.5f;            // R11
    float guard_radius = 10.0f;               // R20
    float stealth_front = 3.0f;               // stealth: tiles a creature sees them, facing it
    float stealth_per_level = 0.5f;           //      more (or less) for each level it has over the player
    float stealth_front_min = 1.0f, stealth_front_max = 6.0f;
    float stealth_behind = 0.5f;              //      from behind: almost touching
    std::uint32_t respawn_retry_ms = 10'000;  // R8
    std::uint32_t respawn_max_delays = 3;     // R8
    float respawn_blocking_radius = 2.0f;     // R8
    float graveyard_clearance = 24.0f;        // R3 asks for 10; more, for the sight (up to 12) of a stronger one that wanders
    float npc_start_clearance = 3.0f;         // R3: fixed NPCs, from any start location
    float npc_spacing = 2.0f;                 // R3: fixed NPCs, from each other
    float weaker_site_clearance = 45.0f;      // creatures of a province, from the sites of another one...
    int weaker_site_levels = 5;               // ...this many levels below
    float place_clearance = 6.0f;             // wild creatures, from the plan of any place (up to 8)
    std::uint32_t persist_on_shutdown_secs = 60;  // R7
    std::uint32_t gossip_per_second = 2;
    std::uint32_t query_per_second = 20;
    std::uint32_t path_check_ms = 300;        // R10: how often a walker looks at its way again
    std::uint32_t path_max_nodes = 1024;      // R10: per search
    std::uint32_t path_nodes_per_tick = 6000;  // R24: all the searches of a tick together (the last one may go over)
    std::uint32_t load_log_ms = 60'000;
    std::uint64_t seed = 1347;                // levels, wander, random respawn times
    std::uint32_t world_map = 0;              // map whose points of interest anchor spawns
};

enum class AiState : std::uint8_t { idle, combat, flee, evade, dead };

// Who fights together: a pack of the generated ones (map 0) or of spawn_at (its map).
struct PackKey {
    bool requested = false;
    std::uint32_t map_id = 0;
    std::uint32_t pack_id = 0;  // 0 = alone
    auto operator<=>(const PackKey&) const = default;
};

// One creature's runtime state (in memory only, never saved).
struct CreatureState : Component {
    const CreatureTemplate* tmpl = nullptr;
    std::uint64_t spawn_id = 0;  // 0 = spawned by spawn() (quests, GM): no respawn
    Position home;
    MovementType movement = MovementType::idle;
    float wander_radius = 0.0f;
    PackKey pack;  // its members enter combat together (R12)
    float health_mult = 1.0f, damage_mult = 1.0f;  // group size (SpawnRequest)
    ObjectGuid summoner;  // the boss that called it
    std::shared_ptr<const PatrolRoute> patrol;
    std::size_t patrol_stop = 0;
    bool patrol_back = false;
    std::uint64_t patrol_wait_until_ms = 0;

    AiState state = AiState::idle;
    ObjectGuid target;          // current victim (also used when there is no ICombat)
    ObjectGuid flee_from;
    Position combat_start;      // leash is measured from here (R11)
    std::uint64_t last_progress_ms = 0;  // last damage done or taken
    std::uint64_t flee_until_ms = 0;
    bool fled_this_combat = false;
    bool attacking = false;
    bool ranged_failed = false;
    std::uint64_t next_aggro_check_ms = 0;
    std::uint64_t seen_ms = 0;  // the last time that a player was close (wake_near_players)
    bool asleep = false;
    std::uint64_t next_wander_ms = 0;
    std::optional<Position> wander_to;
    std::optional<Position> flee_to;
    std::uint64_t next_flee_plan_ms = 0;
    std::uint64_t corpse_until_ms = 0;

    // The way it is walking (walk_to). No points = straight to the goal.
    std::vector<PathPoint> path;
    std::size_t path_next = 0;
    PathPoint path_goal;
    std::uint64_t next_path_check_ms = 0;
    std::uint64_t blocked_since_ms = 0;  // no way to its target; 0 = there is

    // Its own spells (creature_spells.cpp): when each one may be cast again.
    std::vector<std::uint64_t> spell_ready;
    std::uint64_t next_spell_check_ms = 0;

    // Written by its boss script (boss_fights.cpp).
    bool in_script = false;
    const script::Phase* phase = nullptr;
    float damage_taken = 1.0f, script_damage = 1.0f, script_haste = 1.0f;
    void leave_script() {
        in_script = false;
        phase = nullptr;
        damage_taken = script_damage = script_haste = 1.0f;
    }
};

// A place where a creature (re)appears.
struct SpawnPoint {
    std::uint64_t spawn_id = 0;  // stable: hash(seed, map, rule or fixed index, anchor, index)
    std::uint32_t entry = 0;
    Position position;
    std::uint8_t level_min = 1, level_max = 1;
    std::uint32_t respawn_secs = 0;  // 0 = by template override or rank
    MovementType movement = MovementType::idle;
    float wander_radius = 0.0f;
    std::uint32_t pack_id = 0;
    std::shared_ptr<const PatrolRoute> patrol;

    ObjectGuid alive;               // the creature standing there now (or its corpse)
    std::uint64_t respawn_at_ms = 0;  // when it may appear again (world clock)
    std::uint32_t delays = 0;         // R8
    bool persisted = false;           // a row in characters.creature_respawn (R7)
};

// What a player has open with an NPC (the last menu sent).
struct GossipSession : Component {
    ObjectGuid npc;
    std::vector<GossipOption> options;
};

class CreaturesService final : public ICreatures {
public:
    CreaturesService(World& world, CreatureData data, Settings settings);

    // --- ICreatures ---
    const CreatureInfo* info(std::uint32_t entry) const override;
    Creature* spawn(std::uint32_t entry, const Position& position) override;
    void despawn(ObjectGuid creature) override;
    bool has_npc_flag(const Creature& creature, NpcFlag flag) const override;
    CreatureAttack attack_info(const Creature& creature) const override;
    bool is_evading(const Creature& creature) const override;
    bool can_interact(const Player& player, const Creature& npc, NpcFlag flag) const override;
    void corpse_looted(ObjectGuid creature) override;
    bool is_corpse(ObjectGuid creature) const override;
    Creature* spawn_at(const SpawnRequest& request) override;
    void despawn_map(std::uint32_t map_id) override;
    bool in_combat(const Creature& creature) const override;
    float spell_damage_multiplier(const Creature& creature) const override;
    float damage_taken_multiplier(const Creature& creature) const override;
    std::vector<Position> spawn_positions(std::uint32_t entry) const override;
    std::vector<std::uint32_t> entries() const override;
    std::uint32_t immune_mechanics(const Creature& creature) const override;

    // --- driven by the system ---
    void update(std::chrono::milliseconds elapsed);
    void shutdown();
    void on_killed(const CreatureKilled& event);
    void on_damage(const DamageDealt& event);
    void wake(ObjectGuid creature) override;

    // Spawn points: generated once from the data and the terrain, on the first
    // update (other systems' services exist by then). Deterministic (R2).
    std::vector<SpawnPoint> generate_spawn_points() const;
    void add_spawn_point(SpawnPoint point);  // also for tests
    const std::vector<SpawnPoint>& spawn_points() const { return points_; }
    bool populated() const { return populated_; }

    // --- gossip and queries (gossip.cpp) ---
    void handle_gossip_hello(Session& session, Packet& packet);
    void handle_gossip_select(Session& session, Packet& packet);
    void handle_creature_query(Session& session, Packet& packet);
    void forget_session(std::uint64_t session_id) { rate_windows_.erase(session_id); }

    // --- for the boss scripts (boss_fights.cpp) ---
    // A creature called by `boss`, fighting `prey` from the start (if any).
    Creature* summon(const SpawnRequest& request, ObjectGuid boss, const Player* prey);
    // False if it cannot be now: another cast, nobody in range, in sight...
    bool cast_at(Creature& creature, CreatureState& state, std::uint32_t spell_id, SpellTarget who);
    const BossFights& fights() const { return fights_; }
    void on_entered_world(ObjectGuid player) { fights_.on_entered_world(player); }

    void join_pack(Creature& creature, const PackKey& pack);
    std::size_t awake_count() const { return awake_.size(); }
    std::size_t creature_count() const { return managed_.size(); }

    const CreatureData& data() const { return data_; }
    const Settings& settings() const { return settings_; }
    CreatureState* state_of(const Creature& creature) const;

private:
    // creatures.cpp
    Creature* spawn_instance(const CreatureTemplate& tmpl, const Position& position, std::uint8_t level,
                             SpawnPoint* point, float health_mult = 1.0f, float damage_mult = 1.0f);
    void schedule(const SpawnPoint& point);
    void wake_near_players();
    void report_load(std::uint64_t took_us);
    std::shared_ptr<const PatrolRoute> resolve_patrol(const FixedSpawn& fixed, std::uint32_t map_id, float x, float y,
                                                      const std::string& place) const;
    void remove_creature(ObjectGuid guid, bool schedule_respawn);
    void start_populate();
    void finish_populate(const std::unordered_map<std::uint64_t, std::int64_t>& saved_respawns);
    void respawn_due_points();
    std::uint32_t respawn_secs_for(const SpawnPoint& point, const CreatureTemplate& tmpl);
    SpawnPoint* point_of(std::uint64_t spawn_id);
    void save_respawn(SpawnPoint& point, std::uint8_t rank);
    void delete_respawn(SpawnPoint& point);
    std::uint8_t roll_level(std::uint8_t low, std::uint8_t high);

    // creature_ai.cpp
    void update_ai(Creature& creature, CreatureState& state, float dt);
    bool falls_asleep(Creature& creature, CreatureState& state);
    void update_patrol(Creature& creature, CreatureState& state, float dt);
    void fight_from_afar(Creature& creature, CreatureState& state, Entity& target, float dt);
    void approach(Creature& creature, CreatureState& state, const Entity& target, float reach, float dt);
    void stop_swinging(Creature& creature, CreatureState& state);
    bool is_displaced(const Creature& creature, const CreatureState& state) const;
    void check_threat(Creature& creature, CreatureState& state);
    void attacked_by(Creature& creature, CreatureState& state, Entity& attacker);
    void check_aggro(Creature& creature, CreatureState& state);
    // How far it notices the candidate: no limit unless it hides (06: stealth, invisibility).
    float sight_of_hidden(const Creature& creature, const Entity& candidate) const;
    void update_idle(Creature& creature, CreatureState& state, float dt);
    void update_combat(Creature& creature, CreatureState& state, float dt);
    void update_flee(Creature& creature, CreatureState& state, float dt);
    void update_evade(Creature& creature, CreatureState& state, float dt);
    void start_combat(Creature& creature, CreatureState& state, Entity& target, bool call_for_help);
    void call_for_help(Creature& creature, CreatureState& state, Entity& target);
    void start_flee(Creature& creature, CreatureState& state, ObjectGuid from);
    void evade(Creature& creature, CreatureState& state, const char* reason);
    // One step in a straight line. `stop` = centre distance at which it arrives.
    enum class Step { moving, arrived, blocked };
    // `keep_dry`: a step from dry land into water counts as blocked.
    Step step_towards(Creature& creature, float x, float y, float speed, float dt, float stop, bool keep_dry = false);
    // The same, but round whatever is in the way (R10). blocked = there is no way.
    // `keep_dry` as in step_towards.
    Step walk_to(Creature& creature, CreatureState& state, float x, float y, float speed, float dt, float stop, bool keep_dry = false);
    void plan_flee(Creature& creature, CreatureState& state);
    bool leaves_wander_area(const CreatureState& state) const;
    Step step_home(Creature& creature, CreatureState& state, float speed, float dt);
    bool line_of_sight(const Position& from, const Position& to) const;
    bool unit_alive(const Entity& unit) const;
    std::uint32_t control_flags(const Entity& unit) const;  // ISpells::ControlFlag bits (06)
    float health_pct(const Entity& unit) const;
    float distance(const Entity& a, const Entity& b) const;
    bool is_gray_for(std::uint8_t creature_level, std::uint8_t player_level) const;
    void send_reaction(const Creature& creature, AiReaction reaction);

    // creature_spells.cpp
    Entity* spell_target(Creature& creature, const CreatureState& state, SpellTarget who, float range);
    void ready_spells(CreatureState& state);
    bool cast_own_spell(Creature& creature, CreatureState& state);

    // gossip.cpp
    std::optional<GossipFailure> check_interaction(const Player& player, const Creature& npc, NpcFlag flag) const;
    void close_far_gossips();
    bool rate_limited(std::uint64_t session_id, bool gossip);

    World& world_;
    CreatureData data_;
    Settings settings_;
    std::mt19937_64 rng_;

    std::vector<SpawnPoint> points_;
    std::unordered_map<std::uint64_t, std::size_t> point_index_;  // spawn_id -> points_
    std::unordered_set<ObjectGuid, ObjectGuidHash> managed_;      // every creature of this system
    std::unordered_set<ObjectGuid, ObjectGuidHash> awake_;        // the ones update() walks (R25)
    std::map<PackKey, std::vector<ObjectGuid>> packs_;
    // Points waiting for their time, the soonest first. A point whose time has
    // changed since is just skipped: it has another entry.
    using Due = std::pair<std::uint64_t, std::uint64_t>;  // respawn_at_ms, spawn_id
    std::priority_queue<Due, std::vector<Due>, std::greater<>> due_;
    std::uint64_t next_wake_ms_ = 0;
    Pathfinder paths_;
    BossFights fights_;

    struct Load {
        std::uint64_t since_ms = 0, ticks = 0, awake = 0, total_us = 0, max_us = 0;
    } load_;
    bool populate_started_ = false;
    bool populated_ = false;
    std::uint64_t next_gossip_check_ms_ = 0;

    struct RateWindow {
        std::uint64_t gossip_start_ms = 0, query_start_ms = 0;
        std::uint32_t gossip_count = 0, query_count = 0;
    };
    std::unordered_map<std::uint64_t, RateWindow> rate_windows_;
};

// Deterministic 64-bit mixing (splitmix64), for stable spawn ids (R2).
std::uint64_t mix_hash(std::uint64_t a, std::uint64_t b);

}  // namespace tf::s08
