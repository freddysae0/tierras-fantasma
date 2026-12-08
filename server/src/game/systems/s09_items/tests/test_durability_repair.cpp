// Durability and repair (docs/sistemas/09-objetos.md R19-R22; cases 9, 10, 11).
#include "game/systems/s09_items/tests/items_test_support.hpp"
#include "tests/tf_test.hpp"

using namespace tf;
using namespace tf::test::s09;

namespace {

struct Setup {
    test::TestWorld tw{std::vector<std::string>{"s09_items"}};
    std::shared_ptr<FakeInventory> inventory = std::make_shared<FakeInventory>();
    std::shared_ptr<FakeMoney> money = std::make_shared<FakeMoney>();
    std::shared_ptr<FakeStats> stats = std::make_shared<FakeStats>();
    test::FakeClient client = tw.connect();
    Player& player = tw.spawn_player(client);
    IItems& items = items_of(tw);

    Setup() {
        tw.world().services().provide<IInventory>(inventory);
        tw.world().services().provide<IMoney>(money);
        tw.world().services().provide<IUnitStats>(stats);
    }
    std::uint64_t equip(std::uint32_t entry, std::uint8_t slot) {
        const auto guid = items.create_instance(player, entry, 1, ItemSource::gm);
        inventory->equipped[slot] = guid;
        return guid;
    }
};

std::uint32_t loss_of(std::uint32_t max, std::uint32_t pct) { return (max * pct + 99) / 100; }

}  // namespace

TF_TEST(items_death_by_creature_costs_ten_percent_of_equipped) {
    Setup s;
    const auto chest = s.equip(201, 4);
    const auto sword = s.equip(100, 14);
    const auto bag_item = s.items.create_instance(s.player, 202, 1, ItemSource::gm);  // carried, not worn
    s.client.take_received();
    const auto chest_max = s.items.info(201)->max_durability;
    const auto sword_max = s.items.info(100)->max_durability;

    // Case 9.
    s.items.apply_death_durability_loss(s.player, ObjectGuid::make(GuidType::creature, 7));
    TF_CHECK_EQ(s.items.instance(s.player, chest)->durability, chest_max - loss_of(chest_max, 10));
    TF_CHECK_EQ(s.items.instance(s.player, sword)->durability, sword_max - loss_of(sword_max, 10));
    TF_CHECK_EQ(s.items.instance(s.player, bag_item)->durability, s.items.info(202)->max_durability);
    auto update = s.client.expect(Opcode::SMSG_DURABILITY_UPDATE);
    TF_CHECK(update.has_value());
    if (update) TF_CHECK_EQ(update->payload.read_u8().value_or(0), 2);
    TF_CHECK_EQ(count_rows(s.tw.characters_db(), "SELECT durability FROM item_instance WHERE guid = " + std::to_string(chest)),
                static_cast<std::int64_t>(chest_max - loss_of(chest_max, 10)));

    // Killed by a player: nothing.
    const auto before = s.items.instance(s.player, chest)->durability;
    s.items.apply_death_durability_loss(s.player, ObjectGuid::make(GuidType::player, 99));
    TF_CHECK_EQ(s.items.instance(s.player, chest)->durability, before);
    TF_CHECK_EQ(s.stats->recalculations, 0);
}

TF_TEST(items_broken_items_give_nothing_and_recalculate_stats) {
    Setup s;
    const auto sword = s.equip(140, 14);  // uncommon sword with stats
    s.player.level = 12;
    auto bonuses = s.items.bonuses(s.player, sword);
    TF_CHECK(bonuses.stats[static_cast<int>(ItemStat::attack)] > 0);
    TF_CHECK(bonuses.damage_max > 0);

    // Case 10: 5 points left and a death -> 0, never negative, no bonuses.
    instance_mut(s.player, sword).durability = 5;
    s.items.apply_death_durability_loss(s.player, ObjectGuid::make(GuidType::creature, 1));
    TF_CHECK_EQ(s.items.instance(s.player, sword)->durability, 0u);
    TF_CHECK(s.items.instance(s.player, sword)->broken());
    bonuses = s.items.bonuses(s.player, sword);
    TF_CHECK_EQ(bonuses.stats[static_cast<int>(ItemStat::attack)], 0);
    TF_CHECK_EQ(bonuses.damage_max, 0u);
    TF_CHECK_EQ(s.stats->recalculations, 1);  // same tick (R19)
}

TF_TEST(items_spirit_healer_costs_a_quarter_of_everything) {
    Setup s;
    const auto chest = s.equip(201, 4);
    const auto carried = s.items.create_instance(s.player, 202, 1, ItemSource::gm);
    const auto ore = s.items.create_instance(s.player, 400, 3, ItemSource::gm);  // no durability
    s.items.apply_spirit_healer_durability_loss(s.player);
    const auto chest_max = s.items.info(201)->max_durability;
    const auto legs_max = s.items.info(202)->max_durability;
    TF_CHECK_EQ(s.items.instance(s.player, chest)->durability, chest_max - loss_of(chest_max, 25));
    TF_CHECK_EQ(s.items.instance(s.player, carried)->durability, legs_max - loss_of(legs_max, 25));
    TF_CHECK_EQ(s.items.instance(s.player, ore)->durability, 0u);
}

TF_TEST(items_repair_charges_the_exact_cost_or_changes_nothing) {
    Setup s;
    const auto chest = s.equip(201, 4);  // cloth chest, item level 3, common
    const auto max = s.items.info(201)->max_durability;
    instance_mut(s.player, chest).durability = max - 10;
    // 10 points x 1 cornado (common, level 1-10) x 1.2 (chest) = 12.
    TF_CHECK_EQ(s.items.repair_cost(s.player, chest), 12u);
    TF_CHECK_EQ(s.items.repair_cost(s.player, 0), 12u);

    // Case 11: one cornado short -> fails and nothing changes.
    s.money->balance = 11;
    auto failed = s.items.repair(s.player, 0);
    TF_CHECK(!failed.ok);
    TF_CHECK_EQ(failed.cost, 12u);
    TF_CHECK_EQ(s.money->balance, 11u);
    TF_CHECK_EQ(s.items.instance(s.player, chest)->durability, max - 10);

    s.money->balance = 12;
    s.client.take_received();
    auto ok = s.items.repair(s.player, 0);
    TF_CHECK(ok.ok);
    TF_CHECK_EQ(ok.cost, 12u);
    TF_CHECK_EQ(s.money->balance, 0u);
    TF_CHECK_EQ(s.items.instance(s.player, chest)->durability, max);
    TF_CHECK(s.client.expect(Opcode::SMSG_DURABILITY_UPDATE).has_value());
    TF_CHECK_EQ(count_rows(s.tw.characters_db(), "SELECT durability FROM item_instance WHERE guid = " + std::to_string(chest)),
                static_cast<std::int64_t>(max));

    // Nothing to repair: free and ok. Unknown guid: fails.
    TF_CHECK(s.items.repair(s.player, chest).ok);
    TF_CHECK(!s.items.repair(s.player, 999999).ok);
}

TF_TEST(items_repairing_a_broken_item_restores_its_bonuses) {
    Setup s;
    s.player.level = 12;
    const auto sword = s.equip(140, 14);
    instance_mut(s.player, sword).durability = 0;
    TF_CHECK_EQ(s.items.bonuses(s.player, sword).damage_max, 0u);
    s.money->balance = 1000000;
    TF_CHECK(s.items.repair(s.player, sword).ok);
    TF_CHECK(s.items.bonuses(s.player, sword).damage_max > 0);
    TF_CHECK_EQ(s.stats->recalculations, 1);
    // R13 re-checked: below the required level the sword gives nothing.
    s.player.level = 5;
    TF_CHECK_EQ(s.items.bonuses(s.player, sword).damage_max, 0u);
}
