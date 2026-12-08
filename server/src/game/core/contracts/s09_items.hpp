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
    std::uint8_t bonding = 0;  // 0 none, 1 on pickup, 2 on equip, 3 quest
    std::uint8_t bag_slots = 0;  // > 0 if it is a bag
};

class IItems {
public:
    virtual ~IItems() = default;
    virtual const ItemInfo* info(std::uint32_t item_id) const = 0;
    virtual bool can_use(const Player& player, std::uint32_t item_id) const = 0;  // class, level, proficiency
    virtual std::uint64_t next_item_guid() = 0;  // unique instance id for a new item
    // Added by 03: primary stats, armor, ratings and weapon speed of a template,
    // summed by 03 over the equipped items. Default: the item gives nothing.
    virtual UnitStatBonuses stat_bonuses(std::uint32_t /*item_id*/) const { return {}; }
};

}  // namespace tf
