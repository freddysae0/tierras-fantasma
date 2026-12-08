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
    // Added by 07 (death): stops auto attack and casts, and removes the unit from
    // every threat list (R1). Default no-op so older fakes keep compiling; 05 overrides it.
    virtual void stop_combat(Entity& /*unit*/) {}
};

}  // namespace tf
