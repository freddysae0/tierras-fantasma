// Contract of system 09 (docs/sistemas/09-objetos.md). The owner system implements it and
// provides it in install(); others get it from world.services().get<IItems>().
// Adding a method is fine (implement it in the owner, fake it in tests);
// changing or removing one breaks other systems: avoid it.
#pragma once

#include "game/core/contracts/s03_stats.hpp"  // UnitStatBonuses (added by 03)
#include "game/core/entity.hpp"

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace tf {

enum class ItemQuality : std::uint8_t { poor = 0, common, uncommon, rare, epic };

// --- added by 09 --------------------------------------------------------------
enum class ItemBonding : std::uint8_t { none = 0, on_pickup, on_equip, on_use, quest };
// Stat types of item_template (docs/sistemas/09-objetos.md); 0 = none.
enum class ItemStat : std::uint8_t { none = 0, attack, defense, energy, health, crit, energy_regen };
enum ItemFlag : std::uint32_t { item_flag_no_destroy = 1u << 0, item_flag_no_sell = 1u << 1, item_flag_conjured = 1u << 2 };
// Why an item is created or destroyed (item_ledger.reason).
enum class ItemSource : std::uint8_t {
    loot_creature, loot_gather, loot_battle, vendor_buy, vendor_sell, craft_result, craft_reagent, craft_fail_loss,
    trade, mail, mail_expired, auction, battle_supply, destroy_by_player, quest, use, gm, starting_gear,
    inventory  // created or removed by 10 without a more specific reason
};

// One real item (characters.item_instance). The guid never changes.
struct ItemInstance {
    std::uint64_t guid = 0;
    std::uint32_t entry = 0;  // item_template id
    std::uint32_t count = 1;
    std::uint32_t durability = 0;
    std::uint32_t max_durability = 0;  // template + blessing
    bool bound = false;
    std::uint16_t charges = 0;
    ObjectGuid creator;  // "Hecho por…"; empty if not crafted
    std::uint8_t blessing_bonus_pct = 0;
    bool broken() const { return max_durability > 0 && durability == 0; }
};

// What an instance adds to its wearer (all zero when broken).
struct ItemBonuses {
    std::int32_t stats[7] = {};  // indexed by ItemStat
    std::uint32_t armor = 0, block = 0;
    std::uint32_t damage_min = 0, damage_max = 0, weapon_speed_ms = 0;
};

struct RepairResult {
    bool ok = false;
    std::uint64_t cost = 0;  // copper charged (or that was missing)
};

struct ItemInfo {  // read-only view of item_template
    std::uint32_t id = 0;
    std::string name;
    ItemQuality quality = ItemQuality::common;
    std::uint8_t item_class = 0, item_subclass = 0;
    std::uint8_t inventory_type = 0;  // 0 = not equippable; equipment slot type otherwise
    std::uint16_t item_level = 1;
    std::uint8_t required_level = 0;
    std::uint32_t max_stack = 1;
    std::uint32_t buy_price = 0, sell_price = 0;  // in copper (cornados)
    std::uint32_t max_durability = 0;
    std::uint8_t bonding = 0;  // ItemBonding: 0 none, 1 on pickup, 2 on equip, 3 on use, 4 quest
    std::uint8_t bag_slots = 0;  // > 0 if it is a bag
    // --- added by 09 (fields from item_template, docs/sistemas/09-objetos.md "Datos") ---
    std::string description;
    std::uint32_t armor = 0, block = 0;
    std::uint32_t damage_min = 0, damage_max = 0, weapon_speed_ms = 0;  // weapons only
    struct StatLine { std::uint8_t type = 0; std::int32_t value = 0; };  // type: ItemStat
    std::vector<StatLine> stats;  // up to 4
    std::uint32_t allowed_classes = 0, allowed_races = 0;  // bit (id - 1); 0 = any
    std::uint16_t required_profession = 0, required_skill = 0;
    std::uint16_t max_count = 0;  // per character; 0 = unlimited
    bool unique_equipped = false;
    std::uint16_t charges = 0;    // uses per instance; 0 = not consumed by use
    std::uint32_t use_effect_id = 0, battle_effect_id = 0;
    std::uint32_t display_id = 0;
    std::string icon_key;
    std::uint32_t flags = 0;      // ItemFlag bits
    // --- Added by system 05 (combat): shields ---
    std::uint32_t block_value = 0;
};

class IItems {
public:
    virtual ~IItems() = default;
    virtual const ItemInfo* info(std::uint32_t item_id) const = 0;
    virtual bool can_use(const Player& player, std::uint32_t item_id) const = 0;  // class, level, proficiency
    virtual std::uint64_t next_item_guid() = 0;  // unique instance id for a new item

    // --- added by 09: instances, durability and repair ------------------------
    // The methods below have a default body (not pure) so the fakes other
    // systems wrote against the first version of IItems keep compiling.
    // The real implementation is in systems/s09_items.

    // The instance `guid` owned by `player`, or nullptr.
    virtual const ItemInstance* instance(const Player& /*player*/, std::uint64_t /*guid*/) const { return nullptr; }
    virtual std::vector<const ItemInstance*> instances(const Player& /*player*/) const { return {}; }
    // Creates a new instance (stored in item_instance + item_ledger) owned by
    // `player`. Binds it if the template is ON_PICKUP. 0 if the template is
    // unknown or hidden by version, or count is not in [1, max_stack].
    // Placing it in a bag slot is 10's job.
    virtual std::uint64_t create_instance(Player& /*player*/, std::uint32_t /*item_id*/, std::uint32_t /*count*/,
                                          ItemSource /*source*/, ObjectGuid /*creator*/ = {}) { return 0; }
    // Destroys it (logical delete + ledger row). False if the player does not own it.
    virtual bool destroy_instance(Player& /*player*/, std::uint64_t /*guid*/, ItemSource /*source*/) { return false; }
    // Like create_instance, but with a guid that 10 already took from
    // next_item_guid() (10 places stacks first and tells 09 afterwards).
    virtual bool adopt_instance(Player& /*player*/, std::uint64_t /*guid*/, std::uint32_t /*item_id*/,
                                std::uint32_t /*count*/, ItemSource /*source*/) { return false; }
    // Stack size after a split/merge done by 10. False if out of [1, max_stack].
    virtual bool set_instance_count(Player& /*player*/, std::uint64_t /*guid*/, std::uint32_t /*count*/) { return false; }
    // Soulbinds it (ON_EQUIP after the client confirmed, ON_USE when used).
    virtual bool bind(Player& /*player*/, std::uint64_t /*guid*/) { return false; }
    // Spends one charge; at 0 the instance is destroyed (source USE). False if it has no charges.
    virtual bool use_charge(Player& /*player*/, std::uint64_t /*guid*/) { return false; }
    // What the instance adds to its wearer right now: zero if broken or the
    // player no longer meets the requirements (R13, R18, R19).
    virtual ItemBonuses bonuses(const Player& /*player*/, std::uint64_t /*guid*/) const { return {}; }
    // Death: -10 % max durability of the equipped items, nothing if `killer` is a player (R20). Called by 07.
    virtual void apply_death_durability_loss(Player& /*player*/, ObjectGuid /*killer*/) {}
    // Spirit healer (plañidera) resurrection: -25 % of everything the player carries. Called by 07.
    virtual void apply_spirit_healer_durability_loss(Player& /*player*/) {}
    // Repair cost in copper of one instance (guid) or of everything (guid = 0).
    virtual std::uint64_t repair_cost(const Player& /*player*/, std::uint64_t /*guid*/) const { return 0; }
    // Repairs and charges through IMoney; nothing changes if the money is not enough (R22). Called by 11.
    virtual RepairResult repair(Player& /*player*/, std::uint64_t /*guid*/) { return {}; }

    // Added by 03: primary stats, armor, ratings and weapon speed of a template,
    // summed by 03 over the equipped items. Default: the item gives nothing.
    virtual UnitStatBonuses stat_bonuses(std::uint32_t /*item_id*/) const { return {}; }
};

}  // namespace tf
