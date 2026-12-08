// character_inventory through the CharacterStore, SMSG_INVENTORY_FULL on
// entering the world and starting items on the first login (S5, S6).
#include "game/core/game_events.hpp"
#include "game/systems/s10_inventory/tests/fakes.hpp"
#include "tests/tf_test.hpp"

using namespace tf;
using namespace tf::s10;
using namespace tf::s10::test;

namespace {

int rows_of(db::Database& db, ObjectGuid guid) {
    auto stmt = db.prepare("SELECT COUNT(*) FROM character_inventory WHERE owner_guid = ?1");
    stmt.bind(1, static_cast<std::int64_t>(guid.counter()));
    stmt.step();
    return static_cast<int>(stmt.column_int(0));
}

}  // namespace

TF_TEST(inventory_save_and_load_round_trip) {
    Fixture f;
    f.put(0, 4, kChest);
    f.put(0, 17, kBag);
    f.put(1, 3, kOre, 12);
    const Slots saved = f.player->get<InventoryState>()->slots;

    bool saved_ok = false;
    f.tw.world().characters().save(*f.player, [&](bool ok) { saved_ok = ok; });
    f.tw.tick();
    TF_CHECK(saved_ok);
    TF_CHECK_EQ(rows_of(f.tw.characters_db(), f.player->guid()), 3);

    // Save again after a change: rows are rewritten, not duplicated.
    f.player->get<InventoryState>()->slots.erase({1, 3});
    f.tw.world().characters().save(*f.player);
    f.tw.tick();
    TF_CHECK_EQ(rows_of(f.tw.characters_db(), f.player->guid()), 2);
    f.player->get<InventoryState>()->slots = saved;
    f.tw.world().characters().save(*f.player);
    f.tw.tick();

    Player copy(f.player->guid());
    bool loaded = false;
    f.tw.world().characters().load(f.player->guid(), [&](bool ok, std::vector<CharacterPart::Apply> applies) {
        loaded = ok;
        for (auto& apply : applies) apply(copy);
    });
    f.tw.tick();
    TF_CHECK(loaded);
    TF_CHECK(copy.get<InventoryState>() != nullptr);
    if (copy.get<InventoryState>()) TF_CHECK(copy.get<InventoryState>()->slots == saved);

    f.tw.world().characters().erase(f.player->guid());
    f.tw.tick();
    TF_CHECK_EQ(rows_of(f.tw.characters_db(), f.player->guid()), 0);
}

TF_TEST(inventory_first_login_gives_starting_items_and_sends_full) {
    Fixture f;  // warrior: sword, chest and legs equipped, 4 bread
    f.tw.world().events().publish(PlayerEnteredWorld{f.player->guid(), true});
    IInventory& inv = *f.tw.world().services().get<IInventory>();
    TF_CHECK_EQ(inv.equipped_item(*f.player, 14), static_cast<std::uint32_t>(kSword));
    TF_CHECK_EQ(inv.equipped_item(*f.player, 4), static_cast<std::uint32_t>(kChest));
    TF_CHECK_EQ(inv.equipped_item(*f.player, 8), static_cast<std::uint32_t>(kLegs));
    TF_CHECK_EQ(inv.count_item(*f.player, kBread), 4u);
    TF_CHECK_EQ(f.client.count(Opcode::SMSG_INVENTORY_UPDATE), 0u);  // only the full snapshot

    auto full = f.client.expect(Opcode::SMSG_INVENTORY_FULL);
    TF_CHECK(full.has_value());
    if (!full) return;
    ByteBuffer b(std::span(full->payload.data()));
    TF_CHECK_EQ(b.read_u8().value_or(0), 5u);  // containers 0-4
    TF_CHECK_EQ(b.read_u8().value_or(9), 0u);
    TF_CHECK_EQ(b.read_u8().value_or(0), 16u);  // backpack size
    for (int i = 0; i < 4; ++i) {
        b.read_u8();
        TF_CHECK_EQ(b.read_u8().value_or(9), 0u);  // no bags
    }
    TF_CHECK_EQ(b.read_u8().value_or(0), 4u);  // 4 occupied slots
}

TF_TEST(inventory_later_logins_do_not_repeat_starting_items) {
    Fixture f;
    f.tw.world().events().publish(PlayerEnteredWorld{f.player->guid(), false});
    IInventory& inv = *f.tw.world().services().get<IInventory>();
    TF_CHECK_EQ(inv.count_item(*f.player, kBread), 0u);
    TF_CHECK_EQ(f.client.count(Opcode::SMSG_INVENTORY_FULL), 1u);
}
