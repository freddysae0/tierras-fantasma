// Contract of system 03 (docs/sistemas/03-atributos-y-recursos.md). The owner system implements it and
// provides it in install(); others get it from world.services().get<IUnitStats>().
// Adding a method is fine (implement it in the owner, fake it in tests);
// changing or removing one breaks other systems: avoid it.
#pragma once

#include "game/core/entity.hpp"

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace tf {

enum class Stat : std::uint8_t { strength = 0, agility, stamina, intellect, spirit };
enum class PowerType : std::uint8_t { none = 0, mana, rage, energy, focus };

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
};

}  // namespace tf
