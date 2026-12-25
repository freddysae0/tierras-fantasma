// Contract of system 03 (docs/sistemas/03-atributos-y-recursos.md). The owner system implements it and
// provides it in install(); others get it from world.services().get<IUnitStats>().
// Adding a method is fine (implement it in the owner, fake it in tests);
// changing or removing one breaks other systems: avoid it.
#pragma once

#include "game/core/entity.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace tf {

enum class Stat : std::uint8_t { strength = 0, agility, stamina, intellect, spirit };
enum class PowerType : std::uint8_t { none = 0, mana, rage, energy, focus };

// --- Added by system 03 (v0.1) ---------------------------------------------
enum class SecondaryPower : std::uint8_t { none = 0, advantage, temper };

// Combat ratings given by gear (decision 4 of the spec).
enum class CombatRating : std::uint8_t { crit_melee = 0, crit_ranged, crit_spell, haste, hit_melee, hit_spell, dodge, parry, block };
constexpr std::size_t kCombatRatingCount = 9;
constexpr std::size_t kMagicSchoolCount = 6;  // holy, fire, nature, frost, shadow, arcane (DamageSchool 1..6)

// Codes for ISpells::aura_stat_modifier(unit, code): 0-4 are the Stat values;
// the rest are flat bonuses. Rating points use rating_base + CombatRating and
// resistances resistance_base + (DamageSchool - 1).
namespace stat_mod {
constexpr std::uint8_t max_health = 5;
constexpr std::uint8_t max_power = 6;  // rage/energy/focus up to 150; mana flat
constexpr std::uint8_t armor = 7;
constexpr std::uint8_t attack_power = 8;
constexpr std::uint8_t ranged_attack_power = 9;
constexpr std::uint8_t spell_power = 10;
constexpr std::uint8_t mana_per_5 = 11;
constexpr std::uint8_t resistance_base = 12;  // 12..17
constexpr std::uint8_t rating_base = 20;      // 20..28
}  // namespace stat_mod

// What one item (or any other source) adds. IItems::stat_bonuses returns it.
struct UnitStatBonuses {
    std::array<std::int32_t, 5> primary{};  // indexed by Stat
    std::int32_t max_health = 0, max_power = 0, armor = 0;
    std::int32_t attack_power = 0, ranged_attack_power = 0, spell_power = 0, mana_per_5 = 0;
    std::int32_t block_value = 0;
    std::array<std::int32_t, kMagicSchoolCount> resistances{};
    std::array<std::int32_t, kCombatRatingCount> ratings{};
    std::uint32_t weapon_speed_ms = 0;  // > 0 only for weapons
    bool shield = false;
};

// Derived values (table "Valores derivados" of the spec). Percentages in %.
struct DerivedStats {
    std::uint32_t attack_power = 0, ranged_attack_power = 0, spell_power = 0;
    float crit_melee = 0, crit_ranged = 0, crit_spell = 0;
    float dodge = 0, parry = 0, block = 0;
    std::uint32_t block_value = 0;
    float haste = 0, hit_melee = 0, hit_spell = 0;
    std::uint32_t mana_per_5 = 0;
    std::array<std::int32_t, kMagicSchoolCount> resistances{};
    std::uint32_t main_hand_speed_ms = 0, off_hand_speed_ms = 0;  // 0 = no weapon there
};

// Template modifiers of a creature (08: health_mod, mana_mod, armor_mod...).
struct CreatureStatMods {
    float health_mod = 1.0f;
    float mana_mod = 0.0f;  // 0 = the creature has no mana
    float armor_mod = 1.0f;
    bool regen_health = true;  // out of combat: full health in 10 s (08, R15)
};

// --- Added by system 05 (combat) -----------------------------------------
// Derived combat values of a unit (03's table of derived stats), in percent
// where it says _pct. combat_chances() has a default so older fakes compile;
// system 03 overrides it.
struct UnitCombatChances {
    float attack_power = 0.0f;         // melee AP
    float ranged_attack_power = 0.0f;
    float crit_pct = 5.0f;             // physical
    float hit_pct = 0.0f;              // reduces the miss chance
    float dodge_pct = 5.0f;
    float parry_pct = 5.0f;            // 0 if the unit cannot parry
    float block_pct = 0.0f;            // 0 without a shield
    float block_value = 0.0f;
    float haste_pct = 0.0f;
};

class IUnitStats {
public:
    virtual ~IUnitStats() = default;
    virtual std::uint32_t health(const Entity& unit) const = 0;
    virtual std::uint32_t max_health(const Entity& unit) const = 0;
    virtual bool is_alive(const Entity& unit) const = 0;
    // Applies a change (negative = damage) clamped to [0, max]. Returns the
    // amount actually applied. Reaching 0 does not kill: 05/07 decide that.
    virtual std::int32_t modify_health(Entity& unit, std::int32_t delta) = 0;
    virtual void set_health(Entity& unit, std::uint32_t value) = 0;
    virtual PowerType power_type(const Entity& unit) const = 0;
    virtual std::uint32_t power(const Entity& unit) const = 0;
    virtual std::uint32_t max_power(const Entity& unit) const = 0;
    virtual std::int32_t modify_power(Entity& unit, std::int32_t delta) = 0;
    virtual std::uint32_t stat(const Entity& unit, Stat stat) const = 0;  // total with gear and auras
    virtual std::uint32_t armor(const Entity& unit) const = 0;
    // Recompute totals after gear, aura or level changes (called by 06, 10, 04).
    virtual void recalculate(Entity& unit) = 0;

    // --- Added by system 03 (v0.1). Every new method has a neutral default so
    // fakes written against the first version of this contract still compile.

    // Ventaja (rogue) or Temple (monk): points kept on the character (R14).
    virtual SecondaryPower secondary_power_type(const Entity& /*unit*/) const { return SecondaryPower::none; }
    // What the costs in % of the spells are a part of: the mana of the class and
    // level, without Intellect or gear. The other powers, the maximum.
    virtual std::uint32_t base_power(const Entity& unit) const { return max_power(unit); }
    virtual std::uint32_t secondary_power(const Entity& /*unit*/) const { return 0; }
    virtual std::int32_t modify_secondary_power(Entity& /*unit*/, std::int32_t /*delta*/) { return 0; }

    // Derived values for 05 (attack table, damage) and 06 (spell crit, haste).
    virtual DerivedStats derived(const Entity& /*unit*/) const { return {}; }
    // Rating points -> percentage at the unit's level (R7).
    virtual float rating_to_percent(const Entity& /*unit*/, CombatRating /*rating*/, std::int32_t /*points*/) const { return 0.0f; }

    // System 08 calls this when a creature appears: base values by level from
    // 03's tables, times the rank multiplier and the template modifiers. Fills
    // health and power.
    virtual void init_creature(Creature& /*creature*/, std::uint8_t /*level*/, std::uint8_t /*rank*/,
                               const CreatureStatMods& /*mods*/ = {}) {}

    // Health of a creature for the size of the group (25), on top of everything
    // else. It keeps the percentage it had, in combat too.
    virtual void set_health_scale(Creature& /*creature*/, float /*scale*/) {}

    // Sitting (R9, R10): out-of-combat regeneration x1.33. Any action of the
    // unit (moving, casting, attacking, being hit) should stand it up.
    virtual bool is_sitting(const Entity& /*unit*/) const { return false; }
    virtual void stand_up(Entity& /*unit*/) {}
    virtual void sit_down(Entity& /*unit*/) {}  // 06: eating and drinking

    // --- Added by system 05 (default: the base values of UnitCombatChances) ---
    virtual UnitCombatChances combat_chances(const Entity& /*unit*/) const { return {}; }
};

}  // namespace tf
