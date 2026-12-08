// Equipping: slot type, level, proficiency, two-hand weapons, dual wield,
// combat, events and stats (spec 10, R3-R8, cases 5-8).
#include "game/core/game_events.hpp"
#include "game/systems/s10_inventory/tests/fakes.hpp"
#include "tests/tf_test.hpp"

#include <vector>

using namespace tf;
using namespace tf::s10;
using namespace tf::s10::test;

TF_TEST(inventory_equip_picks_the_slot_and_publishes_events) {
    Fixture f;
    std::vector<std::uint8_t> equipped, unequipped;
    f.tw.world().events().subscribe<ItemEquipped>([&](const ItemEquipped& e) { equipped.push_back(e.slot); });
    f.tw.world().events().subscribe<ItemUnequipped>([&](const ItemUnequipped& e) { unequipped.push_back(e.slot); });

    const auto chest = f.put(0, 21, kChest);
    TF_CHECK(f.inventory->equip(*f.player, 1, {0, 21}, chest).ok());
    TF_CHECK_EQ(f.inventory->equipped_item(*f.player, 4), static_cast<std::uint32_t>(kChest));
    TF_CHECK_EQ(equipped.size(), 1u);
    TF_CHECK_EQ(f.stats->recalculations, 1);

    // Another chest swaps places with the first one.
    const auto robe = f.put(0, 22, kRobe);
    TF_CHECK(f.inventory->equip(*f.player, 2, {0, 22}, robe).ok());
    TF_CHECK_EQ(f.at(0, 4)->guid, robe);
    TF_CHECK_EQ(f.at(0, 22)->guid, chest);
    TF_CHECK_EQ(unequipped.size(), 1u);
    TF_CHECK_EQ(f.stats->recalculations, 2);
}

TF_TEST(inventory_equip_checks_slot_level_and_proficiency) {
    Fixture f;
    const auto bread = f.put(0, 21, kBread);
    TF_CHECK(f.inventory->equip(*f.player, 1, {0, 21}, bread).error == InventoryError::INV_NOT_EQUIPPABLE);
    const auto chest = f.put(0, 22, kChest);
    TF_CHECK(f.inventory->swap(*f.player, 2, {0, 22}, chest, {0, 0}, 0).error == InventoryError::INV_WRONG_SLOT);
    const auto helm = f.put(0, 23, kHelmLevel10);
    TF_CHECK(f.inventory->equip(*f.player, 3, {0, 23}, helm).error == InventoryError::INV_CANT_EQUIP_LEVEL);
    const auto plate = f.put(0, 24, kPlate);
    TF_CHECK(f.inventory->equip(*f.player, 4, {0, 24}, plate).error == InventoryError::INV_CANT_EQUIP_PROFICIENCY);
    TF_CHECK_EQ(f.stats->recalculations, 0);

    Fixture high(1, 10);
    const auto helm2 = high.put(0, 21, kHelmLevel10);
    TF_CHECK(high.inventory->equip(*high.player, 1, {0, 21}, helm2).ok());
}

TF_TEST(inventory_rings_fill_slot_one_then_two) {
    Fixture f;
    const auto r1 = f.put(0, 21, kGreenRing);
    const auto r2 = f.put(0, 22, kGreenRing);
    TF_CHECK(f.inventory->equip(*f.player, 1, {0, 21}, r1).ok());
    TF_CHECK(f.inventory->equip(*f.player, 2, {0, 22}, r2).ok());
    TF_CHECK_EQ(f.at(0, 10)->guid, r1);
    TF_CHECK_EQ(f.at(0, 11)->guid, r2);
}

TF_TEST(inventory_two_hand_with_shield_and_full_backpack_is_rejected) {
    Fixture f;
    // A sword in the main hand takes the place the greatsword leaves, so the
    // shield has nowhere to go.
    f.put(0, 14, kSword);
    const auto shield = f.put(0, 15, kShield);
    const auto sword = f.put(0, 21, kGreatsword);
    for (std::uint8_t s = 22; s < 37; ++s) f.put(0, s, kBread);  // backpack full
    TF_CHECK(f.inventory->equip(*f.player, 1, {0, 21}, sword).error == InventoryError::INV_FULL);
    TF_CHECK_EQ(f.at(0, 15)->guid, shield);
    TF_CHECK_EQ(f.at(0, 21)->guid, sword);
}

TF_TEST(inventory_two_hand_moves_shield_to_free_slot) {
    Fixture f;
    const auto shield = f.put(0, 15, kShield);
    const auto sword = f.put(0, 22, kGreatsword);
    TF_CHECK(f.inventory->equip(*f.player, 1, {0, 22}, sword).ok());
    TF_CHECK_EQ(f.at(0, 14)->guid, sword);
    TF_CHECK(f.at(0, 15) == nullptr);
    TF_CHECK_EQ(f.at(0, 21)->guid, shield);  // first free slot of the backpack
    TF_CHECK_EQ(f.inventory->average_item_level(*f.player), 20.0f / 17.0f);

    // Equipping the shield again sends the two-hand weapon to the backpack (R6).
    TF_CHECK(f.inventory->equip(*f.player, 2, {0, 21}, shield).ok());
    TF_CHECK_EQ(f.at(0, 15)->guid, shield);
    TF_CHECK(f.at(0, 14) == nullptr);
    TF_CHECK_EQ(f.at(0, 21)->guid, sword);
}

TF_TEST(inventory_dual_wield_only_for_some_classes) {
    Fixture priest(5);
    priest.put(0, 14, kSword);
    const auto dagger = priest.put(0, 21, kDagger);
    TF_CHECK(priest.inventory->swap(*priest.player, 1, {0, 21}, dagger, {0, 15}, 0).error == InventoryError::INV_CANT_DUAL_WIELD);
    // Auto-equip only considers the main hand for a priest: swaps with it.
    TF_CHECK(priest.inventory->equip(*priest.player, 2, {0, 21}, dagger).ok());
    TF_CHECK_EQ(priest.at(0, 14)->guid, dagger);

    Fixture rogue(4);
    rogue.put(0, 14, kSword);
    const auto dagger2 = rogue.put(0, 21, kDagger);
    TF_CHECK(rogue.inventory->equip(*rogue.player, 1, {0, 21}, dagger2).ok());
    TF_CHECK_EQ(rogue.at(0, 15)->guid, dagger2);
}

TF_TEST(inventory_armor_not_in_combat_weapons_yes) {
    Fixture f;
    f.combat->fighting = true;
    const auto chest = f.put(0, 21, kChest);
    TF_CHECK(f.inventory->equip(*f.player, 1, {0, 21}, chest).error == InventoryError::INV_CANT_EQUIP_IN_COMBAT);
    const auto sword = f.put(0, 22, kSword);
    TF_CHECK(f.inventory->equip(*f.player, 2, {0, 22}, sword).ok());
}

TF_TEST(inventory_dead_cannot_change_equipment) {
    Fixture f;
    f.stats->alive = false;
    const auto sword = f.put(0, 21, kSword);
    TF_CHECK(f.inventory->equip(*f.player, 1, {0, 21}, sword).error == InventoryError::INV_DEAD);
}

TF_TEST(inventory_autostore_unequips_to_backpack) {
    Fixture f;
    std::vector<std::uint32_t> unequipped;
    f.tw.world().events().subscribe<ItemUnequipped>([&](const ItemUnequipped& e) { unequipped.push_back(e.item_id); });
    const auto chest = f.put(0, 4, kChest);
    TF_CHECK(f.inventory->autostore(*f.player, 1, {0, 4}, chest).ok());
    TF_CHECK_EQ(f.at(0, 21)->guid, chest);
    TF_CHECK_EQ(unequipped.size(), 1u);
    TF_CHECK_EQ(f.stats->recalculations, 1);
}
