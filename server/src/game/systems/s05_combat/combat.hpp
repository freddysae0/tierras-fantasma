// System 05 · Combat (docs/sistemas/05-combate.md): the ICombat implementation.
//
// Every unit that fights gets a CombatState component (selection, auto attack,
// combat flag and, for creatures, the threat table and the tap). The system
// keeps the guids of the units with something going on in `active_` and walks
// only those every tick.
#pragma once

#include "common/opcodes.hpp"
#include "game/core/contracts/s03_stats.hpp"
#include "game/core/contracts/s05_combat.hpp"
#include "game/systems/s05_combat/combat_math.hpp"

#include <cstdint>
#include <optional>
#include <random>
#include <unordered_set>
#include <vector>

namespace tf {
class World;
}

namespace tf::s05 {

struct ThreatEntry {
    ObjectGuid source;
    float threat = 0.0f;
};

struct CombatState : Component {
    // Auto attack.
    ObjectGuid victim;
    bool ranged = false;
    std::uint64_t next_swing_ms = 0;
    std::optional<std::uint64_t> last_swing_error_ms;
    // Players: current selection and its rate limit (R25).
    ObjectGuid selection;
    std::uint64_t selection_window_ms = 0;
    std::uint32_t selections_in_window = 0;
    // Combat flag (R19).
    bool in_combat = false;
    std::uint64_t last_hostile_ms = 0;
    // Creatures: threat table, current target and loot rights (R16, R18).
    std::vector<ThreatEntry> threat;
    ObjectGuid threat_target;
    ObjectGuid tapped_by;
    std::uint32_t tapped_group = 0;  // of tapped_by at that moment, and who was in it
    std::vector<ObjectGuid> tapped_members;
};

class Combat final : public ICombat {
public:
    Combat(World& world, CombatTuning tuning, std::uint64_t seed);

    // --- ICombat ---
    std::uint32_t deal_damage(Entity& attacker, Entity& victim, std::uint32_t amount, DamageSchool school,
                              std::uint32_t spell_id, bool critical = false, bool mitigated = false) override;
    std::uint32_t heal(Entity& healer, Entity& target, std::uint32_t amount, std::uint32_t spell_id) override;
    bool in_combat(const Entity& unit) const override;
    bool can_attack(const Entity& attacker, const Entity& victim) const override;
    void add_threat(Entity& creature, const Entity& source, float amount) override;
    ObjectGuid top_threat(const Entity& creature) const override;
    bool start_attack(Entity& attacker, Entity& victim, bool ranged = false) override;
    void stop_attack(Entity& attacker) override;
    ObjectGuid victim_of(const Entity& attacker) const override;
    ObjectGuid selection(const Player& player) const override;
    ObjectGuid tapped_by(const Entity& creature) const override;
    void claim_tap(Entity& creature, const Entity& source) override;
    float threat(const Entity& creature, ObjectGuid source) const override;
    std::vector<ObjectGuid> threat_list(const Entity& creature) const override;
    void clear_threat(Entity& creature) override;
    void remove_threat(Entity& creature, ObjectGuid source) override;
    void stop_combat(Entity& unit) override;

    // --- opcode handlers and tick (system.cpp wires them) ---
    void handle_set_selection(Player& player, ObjectGuid target);
    void handle_attack_start(Player& player, ObjectGuid target, bool ranged);
    void update();
    // A unit left the world (logout, despawn): nobody keeps attacking or hating it.
    void entered_world(ObjectGuid player);
    void forget(ObjectGuid unit);
    // PlayerDied from 07 (also for deaths that did not come through 05).
    void player_died(ObjectGuid player);

    const CombatTuning& tuning() const { return tuning_; }

private:
    struct Weapon {
        std::uint32_t min = 0, max = 0, speed_ms = 0;
        DamageSchool school = DamageSchool::physical;
        float attack_power = 0.0f;
    };

    // Why `attacker` may not start attacking `victim` (nullopt = it may).
    bool is_evading(const Entity& unit) const;  // immune to everything (08, R11)
    std::optional<AttackSwingError> attack_problem(const Entity& attacker, const Entity& victim, bool ranged) const;
    std::optional<Weapon> weapon_of(const Entity& attacker, bool ranged) const;
    UnitCombatChances chances_of(const Entity& unit) const;
    bool is_alive(const Entity& unit) const;

    void process_attack(Entity& attacker, CombatState& state);
    // Applies already-mitigated damage: health, threat, tap, combat, events, log, kill.
    std::uint32_t apply_damage(Entity& attacker, Entity& victim, std::uint32_t amount, DamageSchool school,
                               std::uint32_t spell_id, AttackHitResult result, std::uint32_t blocked);
    void handle_kill(Entity& killer, Entity& victim);
    // Nobody attacks or hates a dead unit any more, and it leaves combat.
    void unit_died(Entity& unit);

    void mark_hostile(Entity& unit);
    void enter_combat(Entity& unit, CombatState& state);
    void send_combat_state(const Player& player, bool in_combat);
    void leave_combat(Entity& unit, CombatState& state);
    bool on_any_threat_table(ObjectGuid unit) const;
    void choose_threat_target(Entity& creature, CombatState& state);
    void stop_attacks_on(ObjectGuid victim);
    void remove_from_threat_tables(ObjectGuid unit);

    void send_swing_error(Entity& attacker, CombatState& state, AttackSwingError reason, bool rate_limited);
    void send_attack_packet(Opcode opcode, const Entity& attacker, ObjectGuid victim);

    World& world_;
    CombatTuning tuning_;
    std::mt19937_64 rng_;
    std::unordered_set<ObjectGuid, ObjectGuidHash> active_;
};

}  // namespace tf::s05
