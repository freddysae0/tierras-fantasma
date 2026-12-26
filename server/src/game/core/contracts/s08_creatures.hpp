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
    mailbox = 1 << 12,  // added by 11: mailboxes are NPCs with this flag (docs/sistemas/11)
    ship_captain = 1 << 13,  // added by 17: sells passages at a port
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
    // --- Added by system 08 (v0.1) -----------------------------------------
    std::string subname;                 // "Herrera", "Posadero"... (empty for monsters)
    std::uint8_t template_faction = 0;   // CreatureFactionCode
    std::uint32_t flags_extra = 0;       // CreatureFlagExtra bits
    std::uint8_t creature_type = 0;      // CreatureKind
    std::string family;                  // beast family: "wolf", "boar"... (skinning, hunter pets)
    std::uint32_t money_min = 0, money_max = 0;  // copper (12)
    std::uint32_t skinning_loot_id = 0;
    bool skinnable = false;
    float combat_radius = 0.35f;         // tiles (05)
    std::uint32_t gossip_menu_id = 0;
    std::string sprite_key;              // look in the client
    Appearance appearance;               // of NPCs (LPC bodies); 21 sends it in SMSG_OBJECT_CREATE
    std::uint8_t race_id = 0;            // of NPCs: 0 lets the client choose by faction
};

// --- Added by system 08 (v0.1) ---------------------------------------------
// creature_template.faction: who the creature is friends with.
enum class CreatureFactionCode : std::uint8_t {
    hostile = 0,             // attacks every player that comes close (if aggressive)
    seal = 1,                // Sello: friendly to Sello players, enemy of Velo
    veil = 2,                // Velo
    neutral_passive = 3,     // never attacks (critters, deer)
    neutral_defensive = 4,   // only fights back
};

// creature_template.flags_extra (spec decision 21-22, R21).
enum class CreatureFlagExtra : std::uint32_t {
    none = 0, no_xp = 1 << 0, civilian = 1 << 1, guard = 1 << 2, no_loot = 1 << 3, critter = 1 << 4,
    no_corpse = 1 << 5,
};

// creature_template.type (decision 18).
enum class CreatureKind : std::uint8_t { beast = 0, humanoid, undead, spirit, elemental, giant, critter };

inline bool has_extra_flag(const CreatureInfo& info, CreatureFlagExtra flag) {
    return (info.flags_extra & static_cast<std::uint32_t>(flag)) != 0;
}

// --- Added by system 05 (combat) -----------------------------------------
// Melee auto attack of a creature instance (08 computes it from
// creature_class_level_stats x template and rank modifiers).
struct CreatureAttack {
    std::uint32_t min_damage = 1;
    std::uint32_t max_damage = 2;
    std::uint32_t attack_time_ms = 2000;
    std::uint8_t school = 0;  // DamageSchool
};

// Bits of ICreatures::immune_mechanics (R16): 1 << Mechanic of 06.
namespace immune_to {
inline constexpr std::uint32_t stun = 1u << 1, root = 1u << 2, fear = 1u << 3, incapacitate = 1u << 4, silence = 1u << 5,
                               slow = 1u << 6, sleep = 1u << 7;
}

// Where a creature walks when nobody bothers it: from stop to stop, and back to
// the first one (loop) or back the way it came.
struct PatrolRoute {
    struct Stop {
        float x = 0.0f, y = 0.0f;
        std::uint32_t wait_ms = 0;
    };
    std::vector<Stop> stops;
    bool loop = true;
};

// A creature placed by another system (dungeon copies, story events). It never
// comes back by itself: its owner spawns it again if it has to.
struct SpawnRequest {
    std::uint32_t entry = 0;
    Position position;
    std::uint8_t level = 0;       // 0 = from the template
    float health_mult = 1.0f;     // on top of rank and template (group size)
    float damage_mult = 1.0f;
    std::uint32_t pack_id = 0;    // the same number = they fight together (0 = alone)
    PatrolRoute patrol = {};      // no stops = what its template says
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

    // --- Added by system 08 (defaults keep older fakes compiling) ----------
    // Evading creatures are immune to everything (R11): 05 and 06 skip them.
    virtual bool is_evading(const Creature& /*creature*/) const { return false; }
    // It has something to do, even with nobody near (R25). 05 calls it for whoever
    // gets a new enemy: asleep it would never let go of them (R19 of 05).
    virtual void wake(ObjectGuid /*creature*/) {}
    // R18 for the NPC windows of other systems (11 vendor, 06 trainer, 10 bank,
    // 17 innkeeper, 07 spirit healer, 16 quests): alive (or a ghost talking to
    // a spirit healer), same faction or neutral, within 4 tiles, the NPC has
    // `flag` and is not in combat.
    virtual bool can_interact(const Player& /*player*/, const Creature& /*npc*/, NpcFlag /*flag*/) const { return false; }
    // 12 calls it when a corpse has been fully looted: it disappears 1 minute
    // later instead of 5 (R22).
    virtual void corpse_looted(ObjectGuid /*creature*/) {}
    // True between CreatureKilled and the despawn of the corpse.
    virtual bool is_corpse(ObjectGuid /*creature*/) const { return false; }

    // --- Added for odd/tasks/juego-completo.md -----------------------------
    // nullptr if the entry does not exist or it cannot stand there.
    virtual Creature* spawn_at(const SpawnRequest& /*request*/) { return nullptr; }
    // Everything on that map goes away: creatures, corpses and their timers.
    virtual void despawn_map(std::uint32_t /*map_id*/) {}
    // Fighting now (not idle, evading nor dead): to close a boss room.
    virtual bool in_combat(const Creature& /*creature*/) const { return false; }
    // 05 multiplies by them: what its spells do (group size, enrage) and what
    // hurts it (a boss behind a shield).
    virtual float spell_damage_multiplier(const Creature& /*creature*/) const { return 1.0f; }
    virtual float damage_taken_multiplier(const Creature& /*creature*/) const { return 1.0f; }
    // Where creatures of this entry appear in the world (16: the areas of a quest on
    // the map). Empty until the world is populated.
    virtual std::vector<Position> spawn_positions(std::uint32_t /*entry*/) const { return {}; }
    virtual std::vector<std::uint32_t> entries() const { return {}; }  // every template
    // The controls that never take on it, by rank or template (immune_to). 06 asks.
    virtual std::uint32_t immune_mechanics(const Creature& /*creature*/) const { return 0; }
};

}  // namespace tf
