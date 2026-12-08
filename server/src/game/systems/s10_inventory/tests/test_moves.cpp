// Moving, swapping, merging, splitting and destroying (spec 10, R10-R16, cases 1-4, 9, 11).
#include "game/systems/s10_inventory/tests/fakes.hpp"
#include "tests/tf_test.hpp"

using namespace tf;
using namespace tf::s10;
using namespace tf::s10::test;

TF_TEST(inventory_swap_two_backpack_items) {
    Fixture f;
    const auto a = f.put(0, 21, kSword);
    const auto b = f.put(0, 22, kChest);
    const auto result = f.inventory->swap(*f.player, 1, {0, 21}, a, {0, 22}, b);
    TF_CHECK(result.ok());
    TF_CHECK_EQ(f.at(0, 21)->guid, b);
    TF_CHECK_EQ(f.at(0, 22)->guid, a);
}

TF_TEST(inventory_move_to_empty_slot_and_stale_guid_is_rejected) {
    Fixture f;
    const auto a = f.put(0, 21, kSword);
    TF_CHECK(f.inventory->swap(*f.player, 1, {0, 21}, a, {0, 30}, 0).ok());
    TF_CHECK(f.at(0, 21) == nullptr);
    TF_CHECK_EQ(f.at(0, 30)->guid, a);
    // The same message again: the item is no longer at the source (R24).
    const auto stale = f.inventory->swap(*f.player, 2, {0, 21}, a, {0, 31}, 0);
    TF_CHECK(stale.error == InventoryError::INV_ITEM_NOT_FOUND);
    TF_CHECK_EQ(f.at(0, 30)->guid, a);
}

TF_TEST(inventory_move_outside_backpack_is_rejected) {
    Fixture f;
    const auto a = f.put(0, 21, kSword);
    TF_CHECK(f.inventory->swap(*f.player, 1, {0, 21}, a, {0, 40}, 0).error == InventoryError::INV_INVALID_SLOT);
    TF_CHECK(f.inventory->swap(*f.player, 1, {0, 21}, a, {1, 0}, 0).error == InventoryError::INV_INVALID_SLOT);  // no bag
    TF_CHECK_EQ(f.at(0, 21)->guid, a);
}

TF_TEST(inventory_merge_stacks_keeps_the_rest_in_source) {
    Fixture f;  // max stack of ore = 20
    const auto src = f.put(0, 21, kOre, 15);
    const auto dst = f.put(0, 22, kOre, 10);
    TF_CHECK(f.inventory->swap(*f.player, 1, {0, 21}, src, {0, 22}, dst).ok());
    TF_CHECK_EQ(f.at(0, 22)->count, 20u);
    TF_CHECK_EQ(f.at(0, 21)->count, 5u);
    TF_CHECK_EQ(f.total(kOre), 25u);
}

TF_TEST(inventory_split_creates_new_instance_and_keeps_total) {
    Fixture f;
    const auto src = f.put(0, 21, kOre, 20);
    TF_CHECK(f.inventory->split(*f.player, 1, {0, 21}, src, {0, 23}, 5).ok());
    TF_CHECK_EQ(f.at(0, 21)->count, 15u);
    TF_CHECK_EQ(f.at(0, 23)->count, 5u);
    TF_CHECK(f.at(0, 23)->guid != src);
    TF_CHECK_EQ(f.total(kOre), 20u);
    // 0 or the whole stack: rejected (case 4).
    TF_CHECK(f.inventory->split(*f.player, 2, {0, 21}, src, {0, 24}, 15).error == InventoryError::INV_INVALID_COUNT);
    TF_CHECK(f.inventory->split(*f.player, 3, {0, 21}, src, {0, 24}, 0).error == InventoryError::INV_INVALID_COUNT);
    // Onto another template: cannot stack.
    const auto sword = f.put(0, 25, kSword);
    (void)sword;
    TF_CHECK(f.inventory->split(*f.player, 4, {0, 21}, src, {0, 25}, 2).error == InventoryError::INV_CANT_STACK);
    TF_CHECK_EQ(f.total(kOre), 20u);
}

TF_TEST(inventory_bag_with_items_cannot_be_removed) {
    Fixture f;
    const auto bag = f.put(0, 17, kBag);
    const auto ore = f.put(1, 0, kOre, 3);
    TF_CHECK(f.inventory->swap(*f.player, 1, {0, 17}, bag, {0, 21}, 0).error == InventoryError::INV_BAG_NOT_EMPTY);
    TF_CHECK(f.inventory->autostore(*f.player, 2, {0, 17}, bag).error == InventoryError::INV_BAG_NOT_EMPTY);
    TF_CHECK(f.inventory->destroy(*f.player, 3, {0, 17}, bag, 1, true).error == InventoryError::INV_BAG_NOT_EMPTY);
    // Emptied, it can go to the backpack; a non-bag cannot go to a bag slot.
    TF_CHECK(f.inventory->swap(*f.player, 4, {1, 0}, ore, {0, 21}, 0).ok());
    TF_CHECK(f.inventory->swap(*f.player, 5, {0, 17}, bag, {0, 22}, 0).ok());
    TF_CHECK(f.inventory->swap(*f.player, 6, {0, 21}, ore, {0, 18}, 0).error == InventoryError::INV_NOT_A_BAG);
}

TF_TEST(inventory_equipped_bag_adds_slots) {
    Fixture f;
    const auto bag = f.put(0, 21, kBag);
    TF_CHECK_EQ(f.inventory->free_slots(*f.player), 15u);
    TF_CHECK(f.inventory->equip(*f.player, 1, {0, 21}, bag).ok());
    TF_CHECK_EQ(f.at(0, 17)->guid, bag);
    TF_CHECK_EQ(f.inventory->free_slots(*f.player), 16u + 6u);
    const auto sword = f.put(0, 22, kSword);
    TF_CHECK(f.inventory->swap(*f.player, 2, {0, 22}, sword, {1, 5}, 0).ok());
    TF_CHECK(f.inventory->swap(*f.player, 3, {1, 5}, sword, {1, 6}, 0).error == InventoryError::INV_INVALID_SLOT);
}

TF_TEST(inventory_destroy_needs_confirm_for_uncommon_and_allows_partial) {
    Fixture f;
    const auto ring = f.put(0, 21, kGreenRing);
    TF_CHECK(f.inventory->destroy(*f.player, 1, {0, 21}, ring, 1, false).error == InventoryError::INV_CONFIRM_REQUIRED);
    TF_CHECK(f.at(0, 21) != nullptr);
    TF_CHECK(f.inventory->destroy(*f.player, 2, {0, 21}, ring, 1, true).ok());
    TF_CHECK(f.at(0, 21) == nullptr);

    const auto ore = f.put(0, 22, kOre, 10);
    TF_CHECK(f.inventory->destroy(*f.player, 3, {0, 22}, ore, 11, false).error == InventoryError::INV_INVALID_COUNT);
    TF_CHECK(f.inventory->destroy(*f.player, 4, {0, 22}, ore, 4, false).ok());
    TF_CHECK_EQ(f.at(0, 22)->count, 6u);
}
