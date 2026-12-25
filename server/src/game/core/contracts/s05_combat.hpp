// Contract of system 05 (docs/sistemas/05-combate.md). The owner system implements it and
// provides it in install(); others get it from world.services().get<ICombat>().
// Adding a method is fine (implement it in the owner, fake it in tests);
// changing or removing one breaks other systems: avoid it.
#pragma once

#include "game/core/entity.hpp"
#include "game/core/game_events.hpp"

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace tf {

class ICombat {
public:
    virtual ~ICombat() = default;
    // Deals damage after mitigation (armor/resistances) unless `mitigated` is
    // already true. Publishes DamageDealt and, if lethal, handles the kill.
    // Returns the final damage applied.
    virtual std::uint32_t deal_damage(Entity& attacker, Entity& victim, std::uint32_t amount, DamageSchool school,
                                      std::uint32_t spell_id, bool critical = false, bool mitigated = false) = 0;
    virtual std::uint32_t heal(Entity& healer, Entity& target, std::uint32_t amount, std::uint32_t spell_id) = 0;
    virtual bool in_combat(const Entity& unit) const = 0;
    virtual bool can_attack(const Entity& attacker, const Entity& victim) const = 0;
    // Threat (08 uses it for creature AI).
    virtual void add_threat(Entity& creature, const Entity& source, float amount) = 0;
    virtual ObjectGuid top_threat(const Entity& creature) const = 0;

    // --- Added by system 05 (defaults keep older fakes compiling) ---------
    // Auto attack (08's AI uses it for creatures; players use CMSG_ATTACK_START).
    // False if the victim cannot be attacked (can_attack) or the attacker has
    // no ranged weapon when `ranged`.
    virtual bool start_attack(Entity& /*attacker*/, Entity& /*victim*/, bool /*ranged*/ = false) { return false; }
    virtual void stop_attack(Entity& /*attacker*/) {}
    virtual ObjectGuid victim_of(const Entity& /*attacker*/) const { return {}; }
    // The player's current selection (CMSG_SET_SELECTION). Empty = none.
    virtual ObjectGuid selection(const Player& /*player*/) const { return {}; }
    // Player with loot/xp rights over a creature (empty = untapped).
    virtual ObjectGuid tapped_by(const Entity& /*creature*/) const { return {}; }
    // R18: a hostile action without damage (06: roots, fear...) also taps the
    // creature for the first player. No-op if already tapped or evading.
    virtual void claim_tap(Entity& /*creature*/, const Entity& /*source*/) {}
    virtual float threat(const Entity& /*creature*/, ObjectGuid /*source*/) const { return 0.0f; }
    // Everybody on the creature's threat table, in no order (08: random targets).
    virtual std::vector<ObjectGuid> threat_list(const Entity& /*creature*/) const { return {}; }
    // Evade (08): wipes the threat table and the tap.
    virtual void clear_threat(Entity& /*creature*/) {}
    // Vanish-like effects (06): takes `source` out of the creature's table.
    virtual void remove_threat(Entity& /*creature*/, ObjectGuid /*source*/) {}

    // Added by 07 (death): stops auto attack and casts, and removes the unit from
    // every threat list (R1). Default no-op so older fakes keep compiling; 05 overrides it.
    virtual void stop_combat(Entity& /*unit*/) {}
};

}  // namespace tf
