// The starting items of inventory.json against the real item catalog (S3 of
// odd/tasks/calidad-del-juego.md): every class starts armed, dressed and fed.
#include "game/core/contracts/s09_items.hpp"
#include "game/core/contracts/s10_inventory.hpp"
#include "game/core/game_events.hpp"
#include "game/systems/s10_inventory/inventory.hpp"
#include "tests/support/test_world.hpp"
#include "tests/tf_test.hpp"

#include <algorithm>
#include <iostream>

using namespace tf;
using namespace tf::s10;

namespace {

constexpr std::uint8_t kClasses = 10;
constexpr std::uint8_t kChestSlot = 4;
constexpr std::uint8_t kMainHandSlot = 14;
constexpr std::uint8_t kConsumable = 0, kWeapon = 2, kArmor = 3;  // item_class
constexpr std::uint8_t kFood = 3, kDrink = 4;                     // subclasses of kConsumable

}  // namespace

TF_TEST(inventory_starting_items_exist_and_can_be_worn_by_every_class) {
    for (std::uint8_t class_id = 1; class_id <= kClasses; ++class_id) {
        test::TestWorld tw({"s09_items", "s10_inventory"});
        TF_CHECK(tw.installed_ok());
        auto client = tw.connect();
        Player& player = tw.spawn_player(client, {.name = "Aldara", .class_id = class_id});
        tw.world().events().publish(PlayerEnteredWorld{player.guid(), true});

        const IItems& items = *tw.world().services().get<IItems>();
        const IInventory& inventory = *tw.world().services().get<IInventory>();
        const auto& rules = dynamic_cast<const Inventory&>(inventory).rules();
        const auto list = rules.starting_items.find(class_id);
        TF_CHECK(list != rules.starting_items.end());
        if (list == rules.starting_items.end()) continue;

        bool fed = false;
        for (const StartingItem& starting : list->second) {
            const ItemInfo* info = items.info(starting.item_id);
            if (!info) std::cerr << "class " << int(class_id) << ": no item " << starting.item_id << "\n";
            TF_CHECK(info != nullptr);
            if (!info) continue;
            TF_CHECK(info->required_level <= 1);
            TF_CHECK(items.can_use(player, starting.item_id));
            if (starting.equip) {
                bool worn = false;
                for (std::uint8_t slot = 0; slot < kEquipmentSlotCount; ++slot) {
                    worn = worn || inventory.equipped_item(player, slot) == starting.item_id;
                }
                if (!worn) std::cerr << "class " << int(class_id) << ": cannot wear " << starting.item_id << "\n";
                TF_CHECK(worn);
            } else {
                TF_CHECK_EQ(inventory.count_item(player, starting.item_id), starting.count);
            }
            fed = fed || (info->item_class == kConsumable && (info->item_subclass == kFood || info->item_subclass == kDrink));
        }
        const ItemInfo* weapon = items.info(inventory.equipped_item(player, kMainHandSlot));
        const ItemInfo* chest = items.info(inventory.equipped_item(player, kChestSlot));
        TF_CHECK(weapon && weapon->item_class == kWeapon);
        TF_CHECK(chest && chest->item_class == kArmor);
        TF_CHECK(fed);
    }
}
