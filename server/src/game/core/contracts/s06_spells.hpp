// Contract of system 06 (docs/sistemas/06-habilidades-talentos-y-auras.md). The owner system implements it and
// provides it in install(); others get it from world.services().get<ISpells>().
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
};

}  // namespace tf
