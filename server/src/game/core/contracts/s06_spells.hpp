// Contract of system 06 (docs/sistemas/06-habilidades-talentos-y-auras.md). The owner system implements it and
// provides it in install(); others get it from world.services().get<ISpells>().
// Adding a method is fine (implement it in the owner, fake it in tests);
// changing or removing one breaks other systems: avoid it.
#pragma once

#include "common/opcodes.hpp"  // SpellFailReason
#include "game/core/entity.hpp"
#include "game/core/game_events.hpp"

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace tf {

class ISpells {
public:
    virtual ~ISpells() = default;
    // Casts a spell server-side (items, creatures, GM). Returns false if not castable.
    virtual bool cast(Entity& caster, std::uint32_t spell_id, ObjectGuid target) = 0;
    virtual bool apply_aura(Entity& target, std::uint32_t spell_id, ObjectGuid caster, std::uint32_t duration_ms = 0) = 0;
    virtual void remove_aura(Entity& target, std::uint32_t spell_id) = 0;
    virtual bool has_aura(const Entity& target, std::uint32_t spell_id) const = 0;
    virtual bool knows_spell(const Player& player, std::uint32_t spell_id) const = 0;
    virtual void learn_spell(Player& player, std::uint32_t spell_id) = 0;
    // Sum of an aura modifier on a stat (03 reads it to compute totals).
    virtual std::int32_t aura_stat_modifier(const Entity& unit, std::uint8_t stat) const = 0;
    // Added by 07 (death): removes every aura except PERSISTS_THROUGH_DEATH ones.
    // Default no-op so older fakes keep compiling; 06 overrides it.
    virtual void remove_auras_on_death(Entity& /*unit*/) {}

    // --- Added by system 06 (v0.1). Every new method has a neutral default so
    // fakes written against the first version of this contract still compile.

    // Bits of control_flags(): what the unit's auras stop it from doing (R16).
    // 21 ignores movement while stunned/rooted/feared/asleep/incapacitated;
    // 05 does not auto-attack while stunned/feared/asleep/incapacitated/pacified.
    enum ControlFlag : std::uint32_t {
        control_stunned = 1u << 0, control_rooted = 1u << 1, control_silenced = 1u << 2, control_feared = 1u << 3,
        control_asleep = 1u << 4, control_incapacitated = 1u << 5, control_pacified = 1u << 6,
        control_stealthed = 1u << 7, control_invisible = 1u << 8,
    };
    virtual std::uint32_t control_flags(const Entity& /*unit*/) const { return 0; }

    // Sum of the percentage modifiers of the unit's auras (e.g. -50 = slowed by half).
    enum class AuraModifier : std::uint8_t {
        speed_pct = 0, damage_done_pct, damage_taken_pct, healing_done_pct, armor_pct,
        power_regen_pct, power_cost_pct, crit_pct, haste_pct, threat_pct,
    };
    virtual std::int32_t aura_modifier(const Entity& /*unit*/, AuraModifier /*kind*/) const { return 0; }

    // Shields (ABSORB) and immunities. ICombat::deal_damage calls it after
    // armor and resistances; returns the damage that is left to apply.
    virtual std::uint32_t absorb_damage(Entity& /*victim*/, std::uint32_t amount, DamageSchool /*school*/) { return amount; }

    // Sends every visible aura of `unit` to `viewer` (21 calls it when `unit`
    // enters the viewer's visibility, like SMSG_AURA_UPDATE_ALL).
    virtual void send_auras_to(Player& /*viewer*/, const Entity& /*unit*/) {}

    virtual bool is_casting(const Entity& /*unit*/) const { return false; }
    // Stops the unit's cast in progress (pushback, death, 05's interrupts).
    virtual void interrupt_cast(Entity& /*unit*/) {}

    // Like cast(), but says why not (09: what an item does is a spell). nullopt = cast.
    virtual std::optional<SpellFailReason> try_cast(Entity& caster, std::uint32_t spell_id, ObjectGuid target) {
        if (cast(caster, spell_id, target)) return std::nullopt;
        return SpellFailReason::SPELL_FAILED_REQUIREMENTS;
    }
    // Sum of the percentages on a primary stat (03 multiplies base, gear and flat bonuses by it).
    virtual std::int32_t aura_stat_pct(const Entity& /*unit*/, std::uint8_t /*stat*/) const { return 0; }
};

}  // namespace tf
