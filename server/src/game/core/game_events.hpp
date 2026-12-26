// Events shared between systems (contract). Who publishes each one is in its
// comment; anyone may subscribe. Add fields only at the end, never remove one:
// other systems compile against this file.
#pragma once

#include "game/core/entity.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace tf {

// --- Sessions and characters (core, 02) -----------------------------------
struct SessionOpened { std::uint64_t session_id; };                    // core
struct SessionClosed { std::uint64_t session_id; ObjectGuid player; }; // core (player may be empty)
// same_body: it never left (its connection was cut in combat, 02 R43). The
// client is new and knows nothing: send it everything, but nothing is loaded again.
struct PlayerEnteredWorld { ObjectGuid player; bool first_login; bool same_body = false; };  // 02
struct PlayerLeavingWorld { ObjectGuid player; };                       // 02, before it is removed

// --- Movement and world (21, 17, 22) --------------------------------------
struct EntityMoved { ObjectGuid entity; Position from; Position to;      // 21
    bool carried = false;  // pushed by something (IMovement::carry), not walking
};
struct ZoneChanged { ObjectGuid player; std::uint32_t old_zone; std::uint32_t new_zone; };  // 17
struct RegionDiscovered { ObjectGuid player; std::uint32_t region_id; std::uint8_t region_level; };  // 17/22
// 17: a player walks into a named place ("town_20"); `first` the first time in its life.
struct PlaceEntered { ObjectGuid player; std::string key; std::uint32_t poi_id; bool first; };

// --- Combat, death (05, 06, 07) -------------------------------------------
enum class DamageSchool : std::uint8_t { physical = 0, holy, fire, nature, frost, shadow, arcane };
struct DamageDealt {                                                     // 05 (also spells from 06)
    ObjectGuid attacker; ObjectGuid victim; std::uint32_t amount; DamageSchool school;
    std::uint32_t spell_id;  // 0 = melee/ranged auto attack
    bool critical;
};
struct HealingDone { ObjectGuid healer; ObjectGuid target; std::uint32_t amount; std::uint32_t spell_id; };  // 05/06
struct EnteredCombat { ObjectGuid entity; };                             // 05
struct LeftCombat { ObjectGuid entity; };                                // 05
struct CreatureKilled {                                                  // 05/07
    ObjectGuid creature; std::uint32_t entry; std::uint8_t level;
    ObjectGuid killer;          // player or creature that dealt the killing blow
    ObjectGuid tapped_by;       // player with loot/xp rights
    // The group that player was in when it claimed the creature (0 = none) and
    // who was in it: see core/kill_credit.hpp.
    std::uint32_t tapped_group = 0;
    std::vector<ObjectGuid> tapped_members;
};
struct PlayerDied { ObjectGuid player; ObjectGuid killer; };            // 07
struct PlayerResurrected { ObjectGuid player; };                        // 07
struct SpellCast { ObjectGuid caster; ObjectGuid target; std::uint32_t spell_id; };  // 06
struct AuraApplied { ObjectGuid target; ObjectGuid caster; std::uint32_t spell_id; };  // 06
struct AuraRemoved { ObjectGuid target; std::uint32_t spell_id; };      // 06

// --- Progression (04, 13, 16, 20) -----------------------------------------
enum class XpSource : std::uint8_t { creature, exploration, gathering, crafting, breach_battle, quest, gm };
struct XpGained { ObjectGuid player; std::uint32_t amount; XpSource source; };  // 04
struct LevelUp { ObjectGuid player; std::uint8_t old_level; std::uint8_t new_level; };  // 04
struct ProfessionSkillUp { ObjectGuid player; std::uint32_t skill_id; std::uint16_t new_value; };  // 13
struct ItemCrafted { ObjectGuid player; std::uint32_t recipe_id; std::uint32_t item_id; std::uint32_t count;  // 13
    std::uint8_t content_level = 0;        // recipe level (04 uses it for crafting XP)
    std::uint8_t difficulty_color = 0xFF;  // at craft time: 0 gray, 1 green, 2 yellow, 3 orange, 0xFF unknown
};
struct ResourceGathered { ObjectGuid player; std::uint32_t node_entry; std::uint32_t item_id; std::uint32_t count;  // 13
    std::uint8_t content_level = 0;        // resource level (04 uses it for gathering XP)
    std::uint8_t difficulty_color = 0xFF;  // at gather time: 0 gray, 1 green, 2 yellow, 3 orange, 0xFF unknown
};
struct QuestCompleted { ObjectGuid player; std::uint32_t quest_id; };   // 16
struct ReputationChanged { ObjectGuid player; std::uint32_t faction_id; std::int32_t new_value; };  // 16

// --- Items and money (09, 10, 11, 12) -------------------------------------
struct ItemAdded { ObjectGuid player; std::uint32_t item_id; std::uint32_t count; };     // 10
struct ItemRemoved { ObjectGuid player; std::uint32_t item_id; std::uint32_t count; };   // 10
struct ItemUsed { ObjectGuid player; std::uint32_t item_id; };                           // 09: a use was spent
struct ItemEquipped { ObjectGuid player; std::uint8_t slot; std::uint32_t item_id; };    // 10
struct ItemUnequipped { ObjectGuid player; std::uint8_t slot; std::uint32_t item_id; };  // 10
struct MoneyChanged { ObjectGuid player; std::int64_t delta; std::uint64_t new_total; };  // 11
struct ItemLooted { ObjectGuid player; std::uint32_t item_id; std::uint32_t count; ObjectGuid source; };  // 12

// --- Social, chat, moderation (14, 15, 19) --------------------------------
struct ChatMessageSent { ObjectGuid sender; std::uint8_t channel_type; };  // 14 (never the text: privacy)
struct GroupChanged { std::uint32_t group_id; };                         // 15
struct AccountSanctioned { std::uint32_t account_id; std::uint8_t kind; };  // 19

// --- Breaches (18) ---------------------------------------------------------
struct BreachBattleResolved { std::uint64_t battle_id; };               // 18
struct HonorableKill { ObjectGuid killer; ObjectGuid victim; std::uint32_t honor; };  // 18 (honor may be 0 by diminishing returns)
// Two characters killed each other too often (18 R44): 19 may turn it into a moderation alert.
struct PvpKillTradeSuspected { ObjectGuid a; ObjectGuid b; std::uint32_t kills_24h; };  // 18

// --- World entities appearing and disappearing (08, 13; read by 21) --------
// Published right after the entity is in the world (World::add_creature...)
// and right before it is removed: 21 sends SMSG_OBJECT_CREATE/DESTROY.
struct EntitySpawned { ObjectGuid entity; };    // 08 creatures, 13 nodes
struct EntityDespawned { ObjectGuid entity; };  // 08 creatures, 13 nodes
// `viewer` has just received the SMSG_OBJECT_CREATE of `entity` (its own one
// too). Whoever keeps state that is only sent when it changes sends it now.
struct EntityShown { ObjectGuid viewer; ObjectGuid entity; };  // 21

// --- Creatures and NPCs (08) ------------------------------------------------
// A player chose an option of an NPC's menu (CMSG_GOSSIP_SELECT_OPTION), already
// validated by 08 (R18). `action` is a GossipAction value (common/opcodes.hpp):
// the owner of that window (11 vendor, 06 trainer, 10 bank, 17 innkeeper,
// 07 spirit healer, 16 quests, 13 profession trainer) opens it.
struct GossipOptionSelected { ObjectGuid player; ObjectGuid npc; std::uint8_t action; };  // 08
// A creature started to evade (R11): its threat and tap are gone (05 may log the encounter).
struct CreatureEvaded { ObjectGuid creature; std::uint32_t entry; };  // 08

// --- Loot (12) -------------------------------------------------------------
// The loot of a corpse is gone: emptied (and every window closed) or expired.
// 08 decides when the corpse disappears.
struct LootCleared { ObjectGuid corpse; bool expired; };                 // 12

// --- Achievements and titles (20) -------------------------------------------
// A character earned an achievement (already saved in its state).
struct AchievementEarned { ObjectGuid player; std::uint32_t achievement_id; std::uint16_t points; };  // 20
// The chosen title changed (0 = none): 21 may refresh what others see, 14 the chat name.
struct TitleChanged { ObjectGuid player; std::uint32_t title_id; bool show_in_chat; };  // 20

}  // namespace tf
