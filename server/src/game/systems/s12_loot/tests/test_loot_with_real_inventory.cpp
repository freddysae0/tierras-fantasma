// Loot with the real objects (09) and inventory (10) systems: the item ids of
// server/data/s12_loot/ exist in server/data/s09_items/ and reach the bags.
#include "game/core/contracts/s08_creatures.hpp"
#include "game/core/contracts/s10_inventory.hpp"
#include "game/core/game_events.hpp"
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

// Every system installed: a bandit spawned by 08 dies, its loot comes from
// table 4 with the coins of creature_template, and its items reach the bags.
TF_TEST(loot_with_all_systems_bandit_corpse_is_looted_into_the_bags) {
    test::TestWorld tw({"*"});
    TF_CHECK(tw.installed_ok());
    auto client = tw.connect();
    auto& player = tw.spawn_player(client, {.name = "Aldara", .position = {0, 50.5f, 50.0f}});
    auto* creatures = tw.world().services().get<ICreatures>();
    auto* service = dynamic_cast<loot::LootService*>(tw.world().services().get<ILoot>());
    TF_CHECK(creatures && service);
    if (!creatures || !service) return;

    // Several bandits until one drops at least one item (chances are below 100 %).
    for (int attempt = 0; attempt < 50; ++attempt) {
        Creature* bandit = creatures->spawn(4, {0, 50.0f, 50.0f});
        TF_CHECK(bandit != nullptr);
        if (!bandit) return;
        tw.world().events().publish(CreatureKilled{bandit->guid(), bandit->entry, bandit->level, player.guid(), player.guid()});
        const auto* loot = service->loot_of(bandit->guid());
        TF_CHECK(loot != nullptr);  // bandits always carry coins
        if (!loot) return;
        TF_CHECK(loot->money >= 5 && loot->money <= 40);
        if (loot->slots.empty()) continue;

        const auto entry = loot->slots[0].item_id;
        const auto loot_id = loot->loot_id;
        const auto corpse = bandit->guid();
        client.send(Opcode::CMSG_LOOT, [&](ByteBuffer& b) { b.write_u64(corpse.raw); });
        client.send(Opcode::CMSG_AUTOLOOT_ALL, [&](ByteBuffer& b) { b.write_u32(loot_id); });
        tw.tick();
        auto* inventory = tw.world().services().get<IInventory>();
        TF_CHECK(inventory && inventory->count_item(player, entry) > 0);
        return;
    }
    TF_CHECK(false);  // 50 bandits without a single item: the table is broken
}
