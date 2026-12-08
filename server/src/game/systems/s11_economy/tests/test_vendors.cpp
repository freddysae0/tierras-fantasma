// Vendors: list, buy, sell, buyback, repair (R5-R14) and the goblin
// "Buen precio" aura (decision C3). Cases 1-4, 6-8 and 13 of the spec.
#include "game/core/contracts/s11_trade.hpp"
#include "game/systems/s11_economy/tests/fakes.hpp"
#include "tests/tf_test.hpp"

using namespace tf;
using namespace tf::s11::test;

namespace {

void buy(test::FakeClient& c, const Creature& vendor, std::uint32_t entry, std::uint32_t count, std::uint64_t expected = 0,
         std::uint32_t request = 1) {
    c.send(Opcode::CMSG_BUY_ITEM, [&](ByteBuffer& b) {
        b.write_u32(request);
        b.write_u64(vendor.guid().raw);
        b.write_u32(entry);
        b.write_u32(count);
        b.write_u64(expected);
    });
}

void sell(test::FakeClient& c, const Creature& vendor, std::uint32_t entry, std::uint32_t count) {
    c.send(Opcode::CMSG_SELL_ITEM, [&](ByteBuffer& b) {
        b.write_u32(2);
        b.write_u64(vendor.guid().raw);
        b.write_u32(entry);
        b.write_u32(count);
    });
}

void buyback(test::FakeClient& c, const Creature& vendor, std::uint8_t slot) {
    c.send(Opcode::CMSG_BUYBACK_ITEM, [&](ByteBuffer& b) {
        b.write_u32(3);
        b.write_u64(vendor.guid().raw);
        b.write_u8(slot);
    });
}

VendorResult result_of(test::FakeClient& c) {
    auto reply = vendor_reply(c);
    return reply ? reply->result : static_cast<VendorResult>(0xFF);
}

}  // namespace

TF_TEST(s11_vendor_list_only_near_a_vendor_npc) {  // R6
    EconomyWorld ew;
    auto client = ew.tw.connect();
    ew.tw.spawn_player(client);
    Creature& near = ew.npc(kSupplier, 3.0f);
    Creature& far = ew.npc(kSupplier, 4.5f);
    Creature& enemy = ew.npc(kSupplier, 1.0f, 1.0f, Faction::veil);  // the player is seal

    client.send(Opcode::CMSG_LIST_INVENTORY, [&](ByteBuffer& b) { b.write_u64(near.guid().raw); });
    ew.tw.tick();
    auto list = client.expect(Opcode::SMSG_LIST_INVENTORY);
    TF_CHECK(list.has_value());
    TF_CHECK_EQ(client.count(Opcode::SMSG_BUYBACK_LIST), 1u);
    if (list) {
        auto b = payload_of(*list);
        TF_CHECK_EQ(b.read_u64().value_or(0), near.guid().raw);
        TF_CHECK_EQ(b.read_u8().value_or(9), 0u);   // the supplier does not repair
        TF_CHECK_EQ(b.read_u8().value_or(0), 19u);  // 19 items for vendor 103 in vendors.json
        TF_CHECK_EQ(b.read_u32().value_or(0), kBread);
        TF_CHECK_EQ(b.read_u32().value_or(0), 25u);
        TF_CHECK_EQ(b.read_i32().value_or(0), -1);  // unlimited
        TF_CHECK_EQ(b.read_u32().value_or(0), 1u);
    }
    for (const Creature* npc : {&far, &enemy}) {
        client.send(Opcode::CMSG_LIST_INVENTORY, [&](ByteBuffer& b) { b.write_u64(npc->guid().raw); });
        ew.tw.tick();
        TF_CHECK_EQ(client.count(Opcode::SMSG_LIST_INVENTORY), 0u);
        TF_CHECK(result_of(client) == VendorResult::VENDOR_TOO_FAR);
    }
}

TF_TEST(s11_vendor_buy_with_exact_money_and_rejections) {  // cases 1-4
    EconomyWorld ew;
    auto client = ew.tw.connect();
    Player& player = ew.tw.spawn_player(client);
    Creature& vendor = ew.npc(kSupplier);

    ew.money().modify_money(player, 49, MoneyReason::gm);
    buy(client, vendor, kBread, 2);  // 50: one cornado short (case 2)
    ew.tw.tick();
    TF_CHECK(result_of(client) == VendorResult::VENDOR_NOT_ENOUGH_MONEY);
    TF_CHECK_EQ(ew.inventory->count_item(player, kBread), 0u);

    ew.money().modify_money(player, 1, MoneyReason::gm);
    buy(client, vendor, kBread, 2, 49);  // case 4: the client expected another price
    ew.tw.tick();
    TF_CHECK(result_of(client) == VendorResult::VENDOR_PRICE_CHANGED);

    ew.inventory->capacity = 1;  // case 3: no room, nothing charged
    buy(client, vendor, kBread, 2, 50);
    ew.tw.tick();
    TF_CHECK(result_of(client) == VendorResult::VENDOR_INV_FULL);
    TF_CHECK_EQ(ew.money().money(player), 50u);

    ew.inventory->capacity = 100;  // case 1: exact money
    buy(client, vendor, kBread, 2, 50);
    ew.tw.tick();
    auto ok = vendor_reply(client);
    TF_CHECK(ok && ok->result == VendorResult::VENDOR_OK && ok->money == 50u);
    TF_CHECK_EQ(ew.money().money(player), 0u);
    TF_CHECK_EQ(ew.inventory->count_item(player, kBread), 2u);

    buy(client, vendor, kOre, 1);  // not in this vendor's list
    ew.tw.tick();
    TF_CHECK(result_of(client) == VendorResult::VENDOR_NOT_SOLD_HERE);
}

TF_TEST(s11_vendor_batches_and_limited_stock_with_restock) {  // R7, R13
    EconomyWorld ew;
    auto client = ew.tw.connect();
    Player& player = ew.tw.spawn_player(client);
    Creature& vendor = ew.npc(kSupplier);
    ew.money().modify_money(player, 100'000, MoneyReason::gm);

    buy(client, vendor, kBandage, 3);  // batch of 5
    ew.tw.tick();
    TF_CHECK(result_of(client) == VendorResult::VENDOR_BAD_COUNT);
    buy(client, vendor, kBandage, 10);  // two batches of 200
    ew.tw.tick();
    auto r = vendor_reply(client);
    TF_CHECK(r && r->result == VendorResult::VENDOR_OK && r->money == 400u);

    buy(client, vendor, kPotion, 10);  // all the stock
    ew.tw.tick();
    TF_CHECK(result_of(client) == VendorResult::VENDOR_OK);
    auto other = ew.tw.connect();  // the stock is shared by every player
    Player& second = ew.tw.spawn_player(other, {.name = "Otro"});
    ew.money().modify_money(second, 1000, MoneyReason::gm);
    buy(other, vendor, kPotion, 1);
    ew.tw.tick();
    TF_CHECK(result_of(other) == VendorResult::VENDOR_OUT_OF_STOCK);
    TF_CHECK_EQ(count_rows(ew.tw.characters_db(), "SELECT current_count FROM vendor_stock WHERE item_entry = 304"), 0);

    ew.tw.advance(std::chrono::seconds(601), std::chrono::seconds(1));
    buy(other, vendor, kPotion, 1);
    ew.tw.tick();
    TF_CHECK(result_of(other) == VendorResult::VENDOR_OK);
}

TF_TEST(s11_vendor_sell_and_buyback_keep_the_last_12) {  // case 6, R10, R11
    EconomyWorld ew;
    auto client = ew.tw.connect();
    Player& player = ew.tw.spawn_player(client);
    Creature& vendor = ew.npc(kSupplier);
    ew.inventory->give(player, kSword, 13);

    for (int i = 0; i < 13; ++i) sell(client, vendor, kSword, 1);
    ew.tw.tick();
    TF_CHECK_EQ(ew.money().money(player), 13u * 17u);
    TF_CHECK_EQ(ew.inventory->count_item(player, kSword), 0u);
    client.take_received();

    // Slot 0 is the newest; there are only 12.
    buyback(client, vendor, 12);
    ew.tw.tick();
    TF_CHECK(result_of(client) == VendorResult::VENDOR_BUYBACK_EMPTY);
    buyback(client, vendor, 0);
    ew.tw.tick();
    auto r = vendor_reply(client);
    TF_CHECK(r && r->result == VendorResult::VENDOR_OK && r->money == 17u);
    TF_CHECK_EQ(ew.money().money(player), 12u * 17u);
    TF_CHECK_EQ(ew.inventory->count_item(player, kSword), 1u);
}

TF_TEST(s11_vendor_cant_sell_quest_items_or_what_you_do_not_have) {  // R9
    EconomyWorld ew;
    auto client = ew.tw.connect();
    Player& player = ew.tw.spawn_player(client);
    Creature& vendor = ew.npc(kSupplier);
    ew.inventory->give(player, kQuestItem, 1);
    sell(client, vendor, kQuestItem, 1);
    sell(client, vendor, kSword, 1);
    ew.tw.tick();
    TF_CHECK(result_of(client) == VendorResult::VENDOR_CANT_SELL);
    TF_CHECK(result_of(client) == VendorResult::VENDOR_ITEM_NOT_FOUND);
    TF_CHECK_EQ(ew.money().money(player), 0u);
}

TF_TEST(s11_vendor_sell_respects_the_money_cap) {  // case 8 through a vendor
    EconomyWorld ew;
    auto client = ew.tw.connect();
    Player& player = ew.tw.spawn_player(client);
    Creature& vendor = ew.npc(kSupplier);
    ew.money().modify_money(player, static_cast<std::int64_t>(s11::kMaxMoney) - 5, MoneyReason::gm);
    ew.inventory->give(player, kSword, 1);
    sell(client, vendor, kSword, 1);
    ew.tw.tick();
    TF_CHECK(result_of(client) == VendorResult::VENDOR_MONEY_CAP);
    TF_CHECK_EQ(ew.inventory->count_item(player, kSword), 1u);
}

TF_TEST(s11_vendor_buyback_cleared_on_logout) {  // case 7, R12
    EconomyWorld ew;
    auto client = ew.tw.connect();
    Player& player = ew.tw.spawn_player(client);
    Creature& vendor = ew.npc(kSupplier);
    ew.inventory->give(player, kSword, 1);
    sell(client, vendor, kSword, 1);
    ew.tw.tick();
    ew.tw.world().events().publish(PlayerLeavingWorld{player.guid()});
    client.take_received();
    buyback(client, vendor, 0);
    ew.tw.tick();
    TF_CHECK(result_of(client) == VendorResult::VENDOR_BUYBACK_EMPTY);
}

TF_TEST(s11_vendor_repair_needs_the_flag_and_the_money) {  // R14
    EconomyWorld ew;
    auto client = ew.tw.connect();
    Player& player = ew.tw.spawn_player(client);
    Creature& supplier = ew.npc(kSupplier);
    Creature& armorer = ew.npc(kArmorer, 0.0f, 1.0f);
    ew.items->pending_repair = 120;
    auto repair = [&](const Creature& npc) {
        client.send(Opcode::CMSG_REPAIR_ITEM, [&](ByteBuffer& b) {
            b.write_u32(4);
            b.write_u64(npc.guid().raw);
            b.write_u64(0);
        });
        ew.tw.tick();
        return vendor_reply(client);
    };
    auto r = repair(supplier);
    TF_CHECK(r && r->result == VendorResult::VENDOR_NOT_A_VENDOR);
    ew.money().modify_money(player, 119, MoneyReason::gm);
    r = repair(armorer);
    TF_CHECK(r && r->result == VendorResult::VENDOR_NOT_ENOUGH_MONEY && r->money == 120u);
    ew.money().modify_money(player, 1, MoneyReason::gm);
    r = repair(armorer);
    TF_CHECK(r && r->result == VendorResult::VENDOR_OK && r->money == 120u);
    TF_CHECK_EQ(ew.money().money(player), 0u);
    r = repair(armorer);
    TF_CHECK(r && r->result == VendorResult::VENDOR_NOTHING_TO_REPAIR);
}

TF_TEST(s11_vendor_good_price_aura_for_goblins) {  // decision C3
    EconomyWorld ew("Economy.GoodPriceSpellId = 777\n");
    auto client = ew.tw.connect();
    Player& player = ew.tw.spawn_player(client, {.name = "Gob", .race_id = 7});
    Creature& vendor = ew.npc(kSupplier);
    ew.spells->auras.insert({player.guid().raw, 777});
    ew.money().modify_money(player, 1000, MoneyReason::gm);
    buy(client, vendor, kPotion, 1, 90);  // 100 - 10 %
    ew.tw.tick();
    TF_CHECK(result_of(client) == VendorResult::VENDOR_OK);
    ew.inventory->give(player, kSword, 1);
    sell(client, vendor, kSword, 1);  // 17 + 10 % rounded down = 18
    ew.tw.tick();
    auto r = vendor_reply(client);
    TF_CHECK(r && r->money == 18u);
}

TF_TEST(s11_vendor_cant_sell_an_item_offered_in_a_trade) {  // case 13
    EconomyWorld ew;
    auto a = ew.tw.connect();
    auto b = ew.tw.connect();
    Player& seller = ew.tw.spawn_player(a, {.name = "Aldara"});
    Player& other = ew.tw.spawn_player(b, {.name = "Bran", .position = {0, 1.0f, 1.0f}});
    Creature& vendor = ew.npc(kSupplier);
    ew.inventory->give(seller, kSword, 1);

    a.send(Opcode::CMSG_INITIATE_TRADE, [&](ByteBuffer& p) { p.write_u64(other.guid().raw); });
    ew.tw.tick();
    auto proposed = b.expect(Opcode::SMSG_TRADE_STATUS);
    TF_CHECK(proposed.has_value());
    if (!proposed) return;
    const std::uint64_t trade_id = payload_of(*proposed).read_u64().value_or(0);
    b.send(Opcode::CMSG_BEGIN_TRADE, [&](ByteBuffer& p) { p.write_u64(trade_id); });
    ew.tw.tick();
    a.send(Opcode::CMSG_SET_TRADE_ITEM, [&](ByteBuffer& p) {
        p.write_u64(trade_id);
        p.write_u8(0);
        p.write_u32(kSword);
        p.write_u32(1);
    });
    ew.tw.tick();
    TF_CHECK_EQ(ew.tw.world().services().get<ITrade>()->locked_count(seller, kSword), 1u);
    sell(a, vendor, kSword, 1);
    ew.tw.tick();
    TF_CHECK(result_of(a) == VendorResult::VENDOR_ITEM_LOCKED);
    TF_CHECK_EQ(ew.inventory->count_item(seller, kSword), 1u);
}
