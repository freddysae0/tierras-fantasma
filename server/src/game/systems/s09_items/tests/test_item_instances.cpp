// Item instances: guid blocks, creation, destruction, binding, charges and
// persistence (docs/sistemas/09-objetos.md R2-R7, R10, R15, R29; cases 1, 2, 7, 13).
#include "game/systems/s09_items/guid_allocator.hpp"
#include "game/systems/s09_items/tests/items_test_support.hpp"
#include "tests/tf_test.hpp"

#include <set>

using namespace tf;
using namespace tf::test::s09;

TF_TEST(items_guid_blocks_never_repeat) {
    test::TestWorld tw;  // core only: migrations applied, no system holding a block
    auto& db = tw.characters_db();
    const auto a = s09::reserve_guid_block(db, "item", 1000);
    TF_CHECK_EQ(a.first, 1u);
    TF_CHECK_EQ(a.end, 1001u);

    // Case 2: a crash after reserving: the next start reserves a new block.
    const auto b = s09::reserve_guid_block(db, "item", 1000);
    TF_CHECK_EQ(b.first, a.end);

    // Seed from MAX(guid): an instance above the allocator moves the start.
    db.exec(
        "INSERT INTO item_instance (guid, entry, owner_guid, created_source, created_at) VALUES (50000, 100, 1, 'GM', 0)");
    const auto c = s09::reserve_guid_block(db, "item", 1000);
    TF_CHECK_EQ(c.first, 50001u);
    TF_CHECK_EQ(count_rows(db, "SELECT next_free FROM guid_allocator WHERE kind = 'item'"), 51001);
}

TF_TEST(items_next_guid_spans_blocks_without_repeating) {
    test::TestWorld tw({"s09_items"}, "Items.GuidBlockSize = 4");
    auto& items = items_of(tw);
    std::set<std::uint64_t> seen;
    std::uint64_t last = 0;
    for (int i = 0; i < 20; ++i) {
        const auto guid = items.next_item_guid();
        TF_CHECK(guid > last);  // case 1: always bigger than every previous one
        seen.insert(guid);
        last = guid;
    }
    TF_CHECK_EQ(seen.size(), 20u);
    TF_CHECK(count_rows(tw.characters_db(), "SELECT next_free FROM guid_allocator WHERE kind = 'item'") > static_cast<std::int64_t>(last));
}

TF_TEST(items_create_instance_writes_row_and_ledger) {
    test::TestWorld tw({"s09_items"});
    auto& items = items_of(tw);
    auto client = tw.connect();
    Player& player = tw.spawn_player(client, {.name = "Aldara"});

    const auto sword = items.create_instance(player, 100, 1, ItemSource::loot_creature);
    TF_CHECK(sword != 0);
    const ItemInstance* inst = items.instance(player, sword);
    TF_CHECK(inst != nullptr);
    if (!inst) return;
    TF_CHECK_EQ(inst->entry, 100u);
    TF_CHECK_EQ(inst->durability, items.info(100)->max_durability);
    TF_CHECK(!inst->bound);  // ON_EQUIP / none: not bound yet
    TF_CHECK(client.expect(Opcode::SMSG_ITEM_INSTANCE_DATA).has_value());

    auto& db = tw.characters_db();
    TF_CHECK_EQ(count_rows(db, "SELECT COUNT(*) FROM item_instance WHERE guid = " + std::to_string(sword) +
                                   " AND location = 1 AND entry = 100"), 1);
    TF_CHECK_EQ(count_rows(db, "SELECT COUNT(*) FROM item_ledger WHERE item_guid = " + std::to_string(sword) +
                                   " AND event = 'CREATE' AND reason = 'LOOT_CREATURE'"), 1);

    // Case 7: ON_PICKUP is bound on creation.
    const auto insignia = items.create_instance(player, 1, 1, ItemSource::starting_gear);
    TF_CHECK(items.instance(player, insignia)->bound);
    TF_CHECK_EQ(count_rows(db, "SELECT bound FROM item_instance WHERE guid = " + std::to_string(insignia)), 1);

    // R10 and unknown templates.
    TF_CHECK_EQ(items.create_instance(player, 300, 21, ItemSource::gm), 0u);  // bread stacks to 20
    TF_CHECK_EQ(items.create_instance(player, 300, 0, ItemSource::gm), 0u);
    TF_CHECK_EQ(items.create_instance(player, 424242, 1, ItemSource::gm), 0u);
    TF_CHECK_EQ(items.instances(player).size(), 2u);
}

TF_TEST(items_bind_count_and_destroy) {
    test::TestWorld tw({"s09_items"});
    auto& items = items_of(tw);
    auto client = tw.connect();
    Player& player = tw.spawn_player(client);
    auto& db = tw.characters_db();

    const auto ring = items.create_instance(player, 241, 1, ItemSource::loot_creature);
    TF_CHECK(items.bind(player, ring));  // case 6: 10 binds after the confirmation
    TF_CHECK(items.instance(player, ring)->bound);
    TF_CHECK_EQ(count_rows(db, "SELECT bound FROM item_instance WHERE guid = " + std::to_string(ring)), 1);

    const auto ore = items.create_instance(player, 400, 5, ItemSource::loot_gather);
    TF_CHECK(items.set_instance_count(player, ore, 12));
    TF_CHECK(!items.set_instance_count(player, ore, 21));
    TF_CHECK(!items.set_instance_count(player, ore, 0));
    TF_CHECK_EQ(count_rows(db, "SELECT count FROM item_instance WHERE guid = " + std::to_string(ore)), 12);

    TF_CHECK(items.destroy_instance(player, ore, ItemSource::destroy_by_player));
    TF_CHECK(items.instance(player, ore) == nullptr);
    TF_CHECK(!items.destroy_instance(player, ore, ItemSource::destroy_by_player));  // already gone
    TF_CHECK_EQ(count_rows(db, "SELECT location FROM item_instance WHERE guid = " + std::to_string(ore)), 9);
    TF_CHECK_EQ(count_rows(db, "SELECT COUNT(*) FROM item_ledger WHERE item_guid = " + std::to_string(ore) +
                                   " AND event = 'DESTROY' AND reason = 'DESTROY_BY_PLAYER' AND count = 12"), 1);

    // Another player cannot touch it.
    auto other_client = tw.connect();
    Player& other = tw.spawn_player(other_client, {.name = "Otro"});
    TF_CHECK(!items.bind(other, ring));
    TF_CHECK(!items.destroy_instance(other, ring, ItemSource::gm));
}

TF_TEST(items_charges_are_spent_and_the_last_use_destroys) {
    test::TestWorld tw({"s09_items"});
    auto& items = items_of(tw);
    auto client = tw.connect();
    Player& player = tw.spawn_player(client);

    const auto bread = items.create_instance(player, 300, 2, ItemSource::vendor_buy);
    TF_CHECK(items.use_charge(player, bread));  // one loaf eaten, one left
    TF_CHECK_EQ(items.instance(player, bread)->count, 1u);

    // Case 13: the last single-use item disappears with a DESTROY/USE row.
    TF_CHECK(items.use_charge(player, bread));
    TF_CHECK(items.instance(player, bread) == nullptr);
    TF_CHECK_EQ(count_rows(tw.characters_db(), "SELECT COUNT(*) FROM item_ledger WHERE item_guid = " +
                                                   std::to_string(bread) + " AND event = 'DESTROY' AND reason = 'USE'"), 1);

    const auto sword = items.create_instance(player, 100, 1, ItemSource::gm);
    TF_CHECK(!items.use_charge(player, sword));  // nothing to spend
}

TF_TEST(items_instances_survive_save_and_load) {
    test::TestWorld tw({"s09_items"});
    auto& items = items_of(tw);
    auto client = tw.connect();
    Player& player = tw.spawn_player(client);

    const auto chest = items.create_instance(player, 201, 1, ItemSource::loot_creature);
    const auto insignia = items.create_instance(player, 1, 1, ItemSource::starting_gear);
    const auto gone = items.create_instance(player, 600, 3, ItemSource::loot_creature);
    items.destroy_instance(player, gone, ItemSource::vendor_sell);
    instance_mut(player, chest).durability = 7;  // changed in memory, written by the save

    bool saved = false;
    tw.world().characters().save(player, [&](bool ok) { saved = ok; });
    TF_CHECK(saved);

    bool loaded = false;
    Player copy(player.guid());
    tw.world().characters().load(player.guid(), [&](bool ok, std::vector<CharacterPart::Apply> applies) {
        loaded = ok;
        for (auto& apply : applies) apply(copy);
    });
    TF_CHECK(loaded);
    TF_CHECK_EQ(items.instances(copy).size(), 2u);
    const ItemInstance* c = items.instance(copy, chest);
    TF_CHECK(c && c->durability == 7 && c->max_durability == items.info(201)->max_durability);
    TF_CHECK(items.instance(copy, insignia) && items.instance(copy, insignia)->bound);
    TF_CHECK(items.instance(copy, gone) == nullptr);
}

TF_TEST(items_player_entering_world_receives_instance_data) {
    test::TestWorld tw({"s09_items"});
    auto& items = items_of(tw);
    auto client = tw.connect();
    Player& player = tw.spawn_player(client);
    items.create_instance(player, 100, 1, ItemSource::gm);
    items.create_instance(player, 400, 4, ItemSource::gm);
    client.take_received();

    tw.world().events().publish(PlayerEnteredWorld{player.guid(), false});
    TF_CHECK_EQ(client.count(Opcode::SMSG_ITEM_INSTANCE_DATA), 2u);
}
