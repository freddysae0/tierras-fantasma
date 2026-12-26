// IMoney (R1-R4) and its persistence (CharacterPart + money_ledger).
#include "game/systems/s11_economy/economy.hpp"
#include "game/systems/s11_economy/money.hpp"
#include "game/systems/s11_economy/tests/fakes.hpp"
#include "tests/tf_test.hpp"

using namespace tf;
using namespace tf::s11::test;

TF_TEST(s11_money_starts_at_zero_and_changes_all_or_nothing) {
    EconomyWorld ew;
    auto client = ew.tw.connect();
    Player& player = ew.tw.spawn_player(client);
    std::vector<MoneyChanged> changes;
    ew.tw.world().events().subscribe<MoneyChanged>([&](const MoneyChanged& e) { changes.push_back(e); });

    TF_CHECK_EQ(ew.money().money(player), 0u);
    TF_CHECK(ew.money().modify_money(player, 3 * 10'000 + 45 * 100 + 12, MoneyReason::loot));  // 3 d 45 r 12 c
    TF_CHECK_EQ(ew.money().money(player), 34'512u);
    TF_CHECK(!ew.money().modify_money(player, -34'513, MoneyReason::vendor_buy));  // R3: one cornado short
    TF_CHECK_EQ(ew.money().money(player), 34'512u);
    TF_CHECK(ew.money().modify_money(player, -34'512, MoneyReason::vendor_buy));
    TF_CHECK_EQ(ew.money().money(player), 0u);
    TF_CHECK_EQ(changes.size(), 2u);
    if (changes.size() == 2) {
        TF_CHECK_EQ(changes[1].delta, -34'512);
        TF_CHECK_EQ(changes[1].new_total, 0u);
    }
}

TF_TEST(s11_money_cap_rejects_the_whole_income) {  // case 8, R4
    EconomyWorld ew;
    auto client = ew.tw.connect();
    Player& player = ew.tw.spawn_player(client);
    TF_CHECK(ew.money().modify_money(player, static_cast<std::int64_t>(s11::kMaxMoney) - 10, MoneyReason::gm));
    TF_CHECK(!ew.money().modify_money(player, 11, MoneyReason::loot));
    TF_CHECK_EQ(ew.money().money(player), s11::kMaxMoney - 10);
    TF_CHECK(ew.money().modify_money(player, 10, MoneyReason::loot));
    TF_CHECK_EQ(ew.money().money(player), s11::kMaxMoney);
}

TF_TEST(s11_money_update_packet_tells_the_client) {
    EconomyWorld ew;
    auto client = ew.tw.connect();
    Player& player = ew.tw.spawn_player(client);
    ew.money().modify_money(player, 500, MoneyReason::loot);
    ew.money().modify_money(player, -200, MoneyReason::repair);
    client.expect(Opcode::SMSG_MONEY_UPDATE);
    auto packet = client.expect(Opcode::SMSG_MONEY_UPDATE);
    TF_CHECK(packet.has_value());
    if (!packet) return;
    auto b = payload_of(*packet);
    TF_CHECK_EQ(b.read_u64().value_or(0), 300u);
    TF_CHECK_EQ(b.read_u64().value_or(0), 200u);
    TF_CHECK_EQ(b.read_u8().value_or(0), 1u);
    TF_CHECK_EQ(b.read_u8().value_or(0), static_cast<std::uint8_t>(MoneyReasonCode::MONEY_REPAIR));
}

// The purse shows what there is from the first moment, not after the first income.
TF_TEST(s11_money_is_told_when_entering_the_world) {
    EconomyWorld ew;
    auto client = ew.tw.connect();
    Player& player = ew.tw.spawn_player(client);
    ew.money().modify_money(player, 500, MoneyReason::loot);
    client.take_received();
    ew.tw.world().events().publish(PlayerEnteredWorld{player.guid(), false});
    auto packet = client.expect(Opcode::SMSG_MONEY_UPDATE);
    TF_CHECK(packet.has_value());
    if (!packet) return;
    auto b = payload_of(*packet);
    TF_CHECK_EQ(b.read_u64().value_or(0), 500u);
    TF_CHECK_EQ(b.read_u64().value_or(9), 0u);  // nothing has come in
}

TF_TEST(s11_money_persists_with_its_ledger) {  // R2
    EconomyWorld ew;
    auto client = ew.tw.connect();
    Player& player = ew.tw.spawn_player(client);
    ew.money().modify_money(player, 1000, MoneyReason::loot);
    ew.money().modify_money(player, -250, MoneyReason::vendor_buy);
    bool saved = false;
    ew.tw.world().characters().save(player, [&](bool ok) { saved = ok; });
    TF_CHECK(saved);
    auto& db = ew.tw.characters_db();
    TF_CHECK_EQ(count_rows(db, "SELECT money FROM character_money"), 750);
    TF_CHECK_EQ(count_rows(db, "SELECT COUNT(*) FROM money_ledger"), 2);
    TF_CHECK_EQ(count_rows(db, "SELECT balance_after FROM money_ledger WHERE reason = 'VENDOR_BUY'"), 750);
    // A second save writes no duplicated ledger rows.
    ew.tw.world().characters().save(player);
    TF_CHECK_EQ(count_rows(db, "SELECT COUNT(*) FROM money_ledger"), 2);

    // Loading the character again gives the same money.
    std::vector<CharacterPart::Apply> applies;
    ew.tw.world().characters().load(player.guid(), [&](bool ok, std::vector<CharacterPart::Apply> a) {
        TF_CHECK(ok);
        applies = std::move(a);
    });
    Player copy(player.guid());
    for (auto& apply : applies) apply(copy);
    TF_CHECK_EQ(ew.money().money(copy), 750u);
}

TF_TEST(s11_money_database_check_refuses_values_out_of_range) {  // R1
    EconomyWorld ew;
    auto& db = ew.tw.characters_db();
    bool threw = false;
    try {
        db.exec("INSERT INTO character_money (character_guid, money) VALUES (1, 10000000000)");
    } catch (const std::exception&) {
        threw = true;
    }
    TF_CHECK(threw);
}
