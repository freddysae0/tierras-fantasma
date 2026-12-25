// IInventory as the other systems use it (loot, vendors, quests, breaches).
#include "game/core/game_events.hpp"
#include "game/systems/s10_inventory/tests/fakes.hpp"
#include "tests/tf_test.hpp"

using namespace tf;
using namespace tf::s10;
using namespace tf::s10::test;

TF_TEST(inventory_contract_add_fills_stacks_then_empty_slots) {
    Fixture f;
    std::uint32_t added_event = 0;
    f.tw.world().events().subscribe<ItemAdded>([&](const ItemAdded& e) { added_event += e.count; });
    IInventory& inv = *f.tw.world().services().get<IInventory>();
    f.put(0, 21, kOre, 15);

    const auto result = inv.add_item(*f.player, kOre, 30);
    TF_CHECK(result.ok);
    TF_CHECK_EQ(result.added, 30u);
    TF_CHECK_EQ(f.at(0, 21)->count, 20u);
    TF_CHECK_EQ(f.at(0, 22)->count, 20u);
    TF_CHECK_EQ(f.at(0, 23)->count, 5u);
    TF_CHECK_EQ(inv.count_item(*f.player, kOre), 45u);
    TF_CHECK_EQ(added_event, 30u);
    TF_CHECK_EQ(f.client.count(Opcode::SMSG_INVENTORY_UPDATE), 1u);
}

TF_TEST(inventory_contract_add_is_all_or_nothing_unless_partial) {
    Fixture f;
    IInventory& inv = *f.tw.world().services().get<IInventory>();
    for (std::uint8_t s = 21; s < 36; ++s) f.put(0, s, kSword);  // one free slot left
    TF_CHECK(inv.can_store(*f.player, kOre, 20));
    TF_CHECK(!inv.can_store(*f.player, kOre, 21));
    const auto none = inv.add_item(*f.player, kOre, 25);
    TF_CHECK(!none.ok);
    TF_CHECK_EQ(none.added, 0u);
    TF_CHECK_EQ(inv.free_slots(*f.player), 1u);
    const auto some = inv.add_item(*f.player, kOre, 25, true);
    TF_CHECK(!some.ok);
    TF_CHECK_EQ(some.added, 20u);
    TF_CHECK_EQ(inv.free_slots(*f.player), 0u);
    TF_CHECK(!inv.add_item(*f.player, 9999, 1).ok);  // unknown template
}

TF_TEST(inventory_contract_remove_never_touches_equipment) {
    Fixture f;
    std::uint32_t removed_event = 0;
    f.tw.world().events().subscribe<ItemRemoved>([&](const ItemRemoved& e) { removed_event += e.count; });
    IInventory& inv = *f.tw.world().services().get<IInventory>();
    f.put(0, 14, kSword);
    f.put(0, 21, kOre, 5);
    f.put(0, 22, kOre, 5);
    TF_CHECK(!inv.remove_item(*f.player, kSword, 1));
    TF_CHECK(!inv.remove_item(*f.player, kOre, 11));
    TF_CHECK(inv.remove_item(*f.player, kOre, 7));
    TF_CHECK_EQ(inv.count_item(*f.player, kOre), 3u);
    TF_CHECK(f.at(0, 21) == nullptr);
    TF_CHECK_EQ(removed_event, 7u);
    TF_CHECK_EQ(inv.equipped_item(*f.player, 14), static_cast<std::uint32_t>(kSword));
}

TF_TEST(inventory_contract_average_item_level) {
    Fixture f;
    IInventory& inv = *f.tw.world().services().get<IInventory>();
    TF_CHECK_EQ(inv.average_item_level(*f.player), 0.0f);
    f.put(0, 4, kChest);  // 3
    f.put(0, 14, kSword);  // 5
    f.put(0, 15, kShield);  // 6
    TF_CHECK_EQ(inv.average_item_level(*f.player), 14.0f / 17.0f);
}

TF_TEST(inventory_contract_take_one_of_a_given_stack) {
    Fixture f;
    const auto first = f.put(0, 21, kBread, 2), second = f.put(0, 22, kBread, 1), worn = f.put(0, 14, kSword);
    TF_CHECK_EQ(f.inventory->stored_item_guid(*f.player, 0, 21), first);
    TF_CHECK_EQ(f.inventory->stored_item_guid(*f.player, 0, 30), 0u);
    TF_CHECK_EQ(f.inventory->stored_item_guid(*f.player, 0, 14), 0u);  // worn, not carried
    TF_CHECK_EQ(f.inventory->stored_item_guid(*f.player, 7, 3), 0u);
    int removed = 0;
    f.tw.world().events().subscribe<ItemRemoved>([&](const ItemRemoved& e) { removed += static_cast<int>(e.count); });
    f.client.take_received();

    TF_CHECK(f.inventory->take_one(*f.player, second));  // that stack, not the first one
    TF_CHECK(f.at(0, 22) == nullptr);
    TF_CHECK_EQ(f.at(0, 21)->count, 2u);
    TF_CHECK(f.inventory->take_one(*f.player, first));
    TF_CHECK_EQ(f.at(0, 21)->count, 1u);
    TF_CHECK(!f.inventory->take_one(*f.player, worn));
    TF_CHECK(!f.inventory->take_one(*f.player, second));
    TF_CHECK_EQ(removed, 2);
    TF_CHECK_EQ(f.client.count(Opcode::SMSG_INVENTORY_UPDATE), 2u);
}
