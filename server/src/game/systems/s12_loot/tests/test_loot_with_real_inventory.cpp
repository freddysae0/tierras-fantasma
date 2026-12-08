// Loot with the real objects (09) and inventory (10) systems: the item ids of
// server/data/s12_loot/ exist in server/data/s09_items/ and reach the bags.
#include "game/core/contracts/s10_inventory.hpp"
#include "game/systems/s12_loot/loot_service.hpp"
#include "tests/support/test_world.hpp"
#include "tests/tf_test.hpp"

using namespace tf;

TF_TEST(loot_with_real_inventory_breach_rewards_reach_the_bags) {
    test::TestWorld tw({"s09_items", "s10_inventory", "s12_loot"});
    TF_CHECK(tw.installed_ok());
    auto client = tw.connect();
    auto& player = tw.spawn_player(client, {.name = "Aldara"});
    auto* loot = tw.world().services().get<ILoot>();
    auto* inventory = tw.world().services().get<IInventory>();
    TF_CHECK(loot && inventory);
    if (!loot || !inventory) return;

    const auto drops = loot->roll(1801, 77);  // a won minor breach
    TF_CHECK(!drops.empty());
    loot->grant(player, drops, 0);
    std::uint32_t stored = 0;
    for (const auto& drop : drops) stored += inventory->count_item(player, drop.item_id) > 0 ? 1 : 0;
    TF_CHECK_EQ(stored, static_cast<std::uint32_t>(drops.size()));
    TF_CHECK_EQ(loot->pending_count(player), std::size_t(0));
}
