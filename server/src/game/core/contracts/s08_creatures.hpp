// Contract of system 08 (docs/sistemas/08-criaturas-y-pnj.md). The owner system implements it and
// provides it in install(); others get it from world.services().get<ICreatures>().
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

enum class NpcFlag : std::uint32_t {
    none = 0, vendor = 1 << 0, trainer = 1 << 1, quest_giver = 1 << 2, innkeeper = 1 << 3,
    flight_master = 1 << 4, banker = 1 << 5, auctioneer = 1 << 6, guard = 1 << 7, spirit_healer = 1 << 8,
    repair = 1 << 9, profession_trainer = 1 << 10, battlemaster = 1 << 11,
};

struct CreatureInfo {  // read-only view of creature_template
    std::uint32_t entry = 0;
    std::string name;
    std::uint8_t min_level = 1, max_level = 1;
    std::uint8_t rank = 0;  // 0 normal, 1 elite, 2 rare elite, 3 boss, 4 rare
    std::uint32_t npc_flags = 0;
    std::uint32_t loot_id = 0;
    float experience_modifier = 1.0f;
    bool no_xp = false;  // flags_extra & NO_XP: summons, event creatures (04 R6)
    std::uint32_t trainer_id = 0;  // added by 06: class trainer (s06_spells/trainers.json), 0 = none
};

// --- Added by system 05 (combat) -----------------------------------------
// Melee auto attack of a creature instance (08 computes it from
// creature_class_level_stats x template and rank modifiers).
struct CreatureAttack {
    std::uint32_t min_damage = 1;
    std::uint32_t max_damage = 2;
    std::uint32_t attack_time_ms = 2000;
    std::uint8_t school = 0;  // DamageSchool
};

class ICreatures {
public:
    virtual ~ICreatures() = default;
    virtual const CreatureInfo* info(std::uint32_t entry) const = 0;
    virtual Creature* spawn(std::uint32_t entry, const Position& position) = 0;
    virtual void despawn(ObjectGuid creature) = 0;
    virtual bool has_npc_flag(const Creature& creature, NpcFlag flag) const = 0;

    // --- Added by system 05 (default: 1-2 damage every 2 s) ---------------
    virtual CreatureAttack attack_info(const Creature& /*creature*/) const { return {}; }
};

}  // namespace tf
