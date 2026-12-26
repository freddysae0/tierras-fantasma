// IUnitStats implementation (docs/sistemas/03-atributos-y-recursos.md).
//
// Every unit (player or creature) gets a StatsState component the first time
// anyone asks about it. Totals are recalculated, never stored (decision 3).
// Regeneration is lazy (decision 7): the state remembers when it was last
// brought up to date, and sync() applies what happened since then: the 2 s
// ticks (health, mana, rage decay, Ventaja/Temple decay) one by one, and the
// continuous resources (energy, focus) in between. The system's update()
// syncs every unit once per world tick, so the network sees regular values.
#pragma once

#include "common/opcodes.hpp"
#include "common/packet.hpp"
#include "game/core/contracts/s03_stats.hpp"
#include "game/core/game_events.hpp"
#include "game/systems/s03_stats/stats_data.hpp"

#include <cstdint>
#include <optional>
#include <string_view>
#include <vector>

namespace tf {
class World;
}

namespace tf::s03 {

// Values read from character_stats on login (R17).
struct SavedVitals {
    std::uint32_t health = 0;
    std::uint32_t power = 0;
    std::uint32_t secondary = 0;
    std::int64_t saved_at = 0;  // unix seconds
};

// Base values of a creature (init_creature), instead of class tables.
struct CreatureBase {
    std::uint32_t health = 1, mana = 0, armor = 0, attack_power = 0;
    bool regen_health = true;
};

struct StatsState : Component {
    bool initialized = false;

    // --- totals (recalculated) ---
    std::array<std::int32_t, 5> base{};
    std::array<std::int32_t, 5> total{};
    std::uint32_t max_health = 1, max_power = 0, armor = 0;
    std::uint32_t base_mana = 0;  // for the 2 % combat regeneration
    DerivedStats derived;
    PowerType power_type = PowerType::none;
    SecondaryPower secondary_type = SecondaryPower::none;
    std::uint32_t secondary_max = 0;
    float power_regen_mult = 1.0f;  // energy/focus speed of the class (monk 1.1)
    std::optional<CreatureBase> creature;  // set for creatures
    float health_scale = 1.0f;             // set_health_scale

    // --- current values ---
    std::uint32_t health = 0;
    double power = 0;  // fractional: energy and focus are continuous, rage decays 2.5
    std::uint32_t secondary = 0;

    // --- regeneration clock (world milliseconds) ---
    std::uint64_t last_continuous_ms = 0;
    std::uint64_t next_tick_ms = 0;
    std::optional<std::uint64_t> last_mana_spend_ms;
    bool combat_flag = false;    // from EnteredCombat/LeftCombat when 05 is not installed
    bool was_in_combat = false;  // at the last tick
    std::uint64_t out_of_combat_since_ms = 0;
    bool sitting = false;
    std::uint64_t sitting_since_ms = 0;

    // --- persistence ---
    std::optional<SavedVitals> restore;

    bool listed = false;  // update() visits this creature (UnitStatsService::active_)

    // --- network: what the clients last saw ---
    bool send_now = false;  // spend or damage: send in this tick
    bool ever_sent = false;
    std::uint64_t last_sent_ms = 0;
    std::uint32_t sent_health = 0, sent_max_health = 0, sent_power = 0, sent_max_power = 0, sent_secondary = 0;

    // --- rate limits ---
    std::optional<std::uint64_t> last_stats_request_ms;
    std::uint64_t stand_window_start_ms = 0;
    std::uint32_t stand_changes_in_window = 0;
};

class UnitStatsService final : public IUnitStats {
public:
    UnitStatsService(World& world, const StatsData& data) : world_(world), data_(data) {}

    // --- IUnitStats ---
    std::uint32_t health(const Entity& unit) const override;
    std::uint32_t max_health(const Entity& unit) const override;
    bool is_alive(const Entity& unit) const override;
    std::int32_t modify_health(Entity& unit, std::int32_t delta) override;
    void set_health(Entity& unit, std::uint32_t value) override;
    PowerType power_type(const Entity& unit) const override;
    std::uint32_t power(const Entity& unit) const override;
    std::uint32_t max_power(const Entity& unit) const override;
    std::uint32_t base_power(const Entity& unit) const override;
    std::int32_t modify_power(Entity& unit, std::int32_t delta) override;
    std::uint32_t stat(const Entity& unit, Stat stat) const override;
    std::uint32_t armor(const Entity& unit) const override;
    void recalculate(Entity& unit) override;
    SecondaryPower secondary_power_type(const Entity& unit) const override;
    std::uint32_t secondary_power(const Entity& unit) const override;
    std::int32_t modify_secondary_power(Entity& unit, std::int32_t delta) override;
    DerivedStats derived(const Entity& unit) const override;
    UnitCombatChances combat_chances(const Entity& unit) const override;
    float rating_to_percent(const Entity& unit, CombatRating rating, std::int32_t points) const override;
    void init_creature(Creature& creature, std::uint8_t level, std::uint8_t rank, const CreatureStatMods& mods = {}) override;
    void set_health_scale(Creature& creature, float scale) override;
    bool is_sitting(const Entity& unit) const override;
    void stand_up(Entity& unit) override;
    void sit_down(Entity& unit) override;

    // --- used by the system (events, handlers, update) ---
    // The state to change it: created and initialised if needed, brought up to
    // date, and in the list of what update() visits.
    StatsState& state(Entity& unit);
    // Recalculates totals; trigger is for metrics (login, equip, level_up, aura, api).
    void recalculate(Entity& unit, std::string_view trigger);
    // On PlayerEnteredWorld: first initialisation (with the saved values) or a recalculation.
    void enter_world(Player& player);
    void on_level_up(Player& player);
    void on_resurrect(Entity& unit);
    void on_damage(const DamageDealt& event);
    void set_combat(Entity& unit, bool in_combat);
    // CMSG_STAND_STATE_CHANGE: false = rejected (combat, dead, rate limit).
    bool request_stand_state(Player& player, StandState wanted);
    bool allow_stats_request(Player& player);
    // Syncs the players and the creatures that are not at rest, and sends
    // SMSG_UNIT_HEALTH where needed.
    void update();

    Packet unit_stats_packet(Entity& unit);
    Packet unit_health_packet(const Entity& unit, const StatsState& s) const;
    Packet stand_state_packet(const Entity& unit, const StatsState& s) const;

private:
    // Lazy regeneration reads change state: the const accessors of the
    // contract go through here (bringing a value up to date is not a change
    // the caller can observe beyond "time passed").
    StatsState& mutable_state(const Entity& unit) const;
    StatsState& synced(Entity& unit);
    void list(const Entity& unit, StatsState& s);
    // Nothing of it changes with time: full (or dead) and out of combat.
    bool at_rest(const StatsState& s) const;
    void initialize(Entity& unit, StatsState& s, std::string_view trigger);
    void compute(Entity& unit, StatsState& s);
    void sync(Entity& unit, StatsState& s);
    void advance_continuous(StatsState& s, std::uint64_t until_ms);
    void apply_tick(Entity& unit, StatsState& s, std::uint64_t tick_ms);
    bool in_combat(const Entity& unit, const StatsState& s) const;
    const PowerInfo& power_info(const StatsState& s) const { return data_.power(s.power_type); }
    double health_tick_amount(const Entity& unit, const StatsState& s) const;
    double mana_tick_amount(const Entity& unit, const StatsState& s, bool spirit_part) const;
    void apply_login_values(Entity& unit, StatsState& s);
    void broadcast(const Entity& unit, const Packet& packet);
    void stand(Entity& unit, StatsState& s, bool notify);
    std::uint8_t level_of(const Entity& unit) const;

    World& world_;
    const StatsData& data_;
    std::uint64_t recalc_count_ = 0;
    // Creatures that may have something to regenerate or to tell. The rest, by
    // the thousands, are brought up to date when somebody asks for them.
    std::vector<ObjectGuid> active_;
};

}  // namespace tf::s03
