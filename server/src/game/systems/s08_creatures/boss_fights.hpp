// Runs the scripts of bosses (boss_script.hpp) while they fight
// (docs/sistemas/08-criaturas-y-pnj.md, "Guiones de jefe").
//
// A fight starts when the boss enters combat and ends when it dies or evades;
// either way everything it made goes with it: summons, areas, shields, phases.
// Actions only run inside update(), never in the middle of somebody's event.
#pragma once

#include "common/opcodes.hpp"
#include "game/core/entity.hpp"
#include "game/systems/s08_creatures/boss_script.hpp"
#include "game/systems/s08_creatures/ground_zones.hpp"

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <random>
#include <set>
#include <string>
#include <unordered_map>
#include <vector>

namespace tf {
class World;
}

namespace tf::s08 {

class CreaturesService;
struct CreatureState;

class BossFights {
public:
    BossFights(World& world, CreaturesService& creatures, std::uint64_t seed);

    void start(Creature& boss, CreatureState& state, const BossScript& script);
    void won(ObjectGuid boss);
    void reset(ObjectGuid boss, const char* reason);
    void update(std::chrono::milliseconds elapsed);
    // Back with a new client, that knows nothing of the fight: it is told again.
    void on_entered_world(ObjectGuid player);

    // The living players of the fight; empty if there is no fight.
    std::vector<Player*> participants(ObjectGuid boss) const;
    std::size_t size() const { return fights_.size(); }
    std::size_t zone_count() const { return zones_.size(); }

private:
    struct TimerRun {
        const script::Timer* timer = nullptr;
        std::uint64_t next_ms = 0;
        std::uint32_t fired = 0;
        std::uint32_t phase = 0;  // 0 = of the whole fight
    };
    struct Pending {
        const script::Action* action = nullptr;
        std::uint64_t due_ms = 0;
        std::uint32_t phase = 0;  // 0 = survives a change of phase
    };
    struct CastRun {
        const script::Action* action = nullptr;
        std::uint64_t until_ms = 0;
        std::uint32_t phase = 0;
    };
    // A zone or a hazard_map with steps still to come.
    struct AreaRun {
        const script::Action* action = nullptr;
        std::vector<GroundArea> areas;   // of the first step
        float push_angle = 0.0f;
        float origin_x = 0.0f, origin_y = 0.0f;  // what it pushes away from
        int tile_x = 0, tile_y = 0;      // hazard_map: where its top left tile falls
        std::uint32_t step = 0;
        std::uint64_t next_ms = 0;
        std::uint32_t phase = 0;
    };
    struct Summoned {
        std::string group;
        ObjectGuid guid;
    };
    struct Shield {
        std::string group;
        std::uint32_t aura = 0;
    };
    struct Fight {
        ObjectGuid boss;
        const BossScript* script = nullptr;
        std::uint32_t entry = 0;
        Position home;
        std::uint64_t started_ms = 0, phase_started_ms = 0, next_look_ms = 0;
        std::size_t phase = 0;
        std::uint32_t phase_serial = 1;  // goes up with every change: tells apart two visits to one phase
        std::vector<bool> health_used;
        std::vector<TimerRun> timers;
        std::vector<Pending> pending;
        std::vector<CastRun> casts;
        std::vector<AreaRun> areas;
        std::vector<Summoned> summons;
        std::optional<Shield> shield;
        std::uint32_t enrage_aura = 0;
        std::vector<ObjectGuid> players;       // taking part now
        std::set<std::uint64_t> audience;      // everybody who was told about it
        std::set<std::string> problems;        // already logged
        bool over = false;
    };

    void end(ObjectGuid boss, EncounterState how, const char* reason);
    void look_for_players(Fight& fight, Creature& boss);
    void check_phase(Fight& fight, Creature& boss);
    void enter_phase(Fight& fight, Creature& boss, std::size_t index);
    void start_timers(Fight& fight, const std::vector<script::Timer>& timers, std::uint32_t phase);
    void queue(Fight& fight, const std::vector<script::Action>& actions, std::uint32_t phase);
    void run_timers(Fight& fight);
    void run_pending(Fight& fight);
    void run_casts(Fight& fight);
    void run_areas(Fight& fight);
    void run(Fight& fight, Creature& boss, const Pending& pending);
    void summon(Fight& fight, Creature& boss, const script::Action& action);
    void start_area(Fight& fight, Creature& boss, const Pending& pending);
    void start_hazard(Fight& fight, Creature& boss, const Pending& pending);
    bool step_area(Fight& fight, AreaRun& area);  // false = that was the last one
    void check_shield(Fight& fight, Creature& boss);
    std::size_t living(const Fight& fight, const std::string& group) const;
    void say(const Creature& boss, const std::string& text, bool yell);
    void send_state(const Fight& fight, EncounterState state, ObjectGuid only = {});
    void problem(Fight& fight, const script::Action& action, const std::string& what);

    std::vector<Position> places(Fight& fight, Creature& boss, const script::Action& action);
    float direction(Fight& fight, const Creature& boss, const script::Angle& angle, float from_x, float from_y);
    const Player* random_player(const Fight& fight);

    World& world_;
    CreaturesService& creatures_;
    std::mt19937_64 rng_;
    GroundZones zones_;
    std::unordered_map<ObjectGuid, std::unique_ptr<Fight>, ObjectGuidHash> fights_;
    std::vector<std::unique_ptr<Fight>> finished_;  // kept until the next update: one of them may be running
};

}  // namespace tf::s08
