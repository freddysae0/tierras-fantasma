// Trade between players (R15-R25). Cases 9-12, 14, 15, 17 and 18 of the spec.
#include "game/core/contracts/s11_trade.hpp"
#include "game/systems/s11_economy/tests/fakes.hpp"
#include "tests/tf_test.hpp"

using namespace tf;
using namespace tf::s11::test;

namespace {

struct Status {
    std::uint64_t trade_id = 0;
    TradeStatus status{};
    TradeReason reason{};
};

std::optional<Status> last_status(test::FakeClient& c) {
    std::optional<Status> last;
    while (auto packet = c.expect(Opcode::SMSG_TRADE_STATUS)) {
        auto b = payload_of(*packet);
        last = Status{*b.read_u64(), static_cast<TradeStatus>(*b.read_u8()), static_cast<TradeReason>(*b.read_u8())};
    }
    return last;
}

std::uint32_t last_revision(test::FakeClient& c) {
    std::uint32_t revision = 0;
    while (auto packet = c.expect(Opcode::SMSG_TRADE_UPDATE)) {
        auto b = payload_of(*packet);
        b.read_u64();
        revision = b.read_u32().value_or(0);
    }
    return revision;
}

// Two seal players next to each other, with a trade window open between them.
struct TradeFixture {
    EconomyWorld ew;
    test::FakeClient a = ew.tw.connect();
    test::FakeClient b = ew.tw.connect();
    Player& aldara = ew.tw.spawn_player(a, {.name = "Aldara"});
    Player& bran = ew.tw.spawn_player(b, {.name = "Bran", .position = {0, 2.0f, 0.0f}});
    std::uint64_t id = 0;

    bool open() {
        a.send(Opcode::CMSG_INITIATE_TRADE, [&](ByteBuffer& p) { p.write_u64(bran.guid().raw); });
        ew.tw.tick();
        auto proposed = last_status(b);
        if (!proposed || proposed->status != TradeStatus::TRADE_PROPOSED) return false;
        id = proposed->trade_id;
        b.send(Opcode::CMSG_BEGIN_TRADE, [&](ByteBuffer& p) { p.write_u64(id); });
        ew.tw.tick();
        auto opened = last_status(a);
        return opened && opened->status == TradeStatus::TRADE_OPEN;
    }
    void set_item(test::FakeClient& c, std::uint8_t slot, std::uint32_t entry, std::uint32_t count) {
        c.send(Opcode::CMSG_SET_TRADE_ITEM, [&](ByteBuffer& p) {
            p.write_u64(id);
            p.write_u8(slot);
            p.write_u32(entry);
            p.write_u32(count);
        });
        ew.tw.tick();
    }
    void set_money(test::FakeClient& c, std::uint64_t amount) {
        c.send(Opcode::CMSG_SET_TRADE_MONEY, [&](ByteBuffer& p) {
            p.write_u64(id);
            p.write_u64(amount);
        });
        ew.tw.tick();
    }
    void accept(test::FakeClient& c, std::uint32_t revision) {
        c.send(Opcode::CMSG_ACCEPT_TRADE, [&](ByteBuffer& p) {
            p.write_u64(id);
            p.write_u32(revision);
        });
        ew.tw.tick();
    }
    ITrade& trade() { return *ew.tw.world().services().get<ITrade>(); }
};

}  // namespace

TF_TEST(s11_trade_normal_exchange_is_complete_and_logged) {  // case 9
    TradeFixture f;
    f.ew.inventory->give(f.aldara, kSword, 1);
    f.ew.inventory->give(f.bran, kBread, 20);
    f.ew.money().modify_money(f.aldara, 10'000 + 500, MoneyReason::gm);  // 1 dobla and 5 reales
    f.ew.money().modify_money(f.bran, 300, MoneyReason::gm);
    TF_CHECK(f.open());

    f.set_item(f.a, 0, kSword, 1);
    f.set_money(f.a, 10'000);
    f.set_item(f.b, 0, kBread, 20);
    TF_CHECK(f.trade().is_trading(f.aldara));
    // Aldara cannot spend the reserved dobla meanwhile (R18).
    TF_CHECK(!f.ew.money().modify_money(f.aldara, -501, MoneyReason::vendor_buy));

    f.ew.tw.advance(std::chrono::milliseconds(2100));
    const std::uint32_t revision = last_revision(f.a);
    TF_CHECK_EQ(revision, 3u);
    f.accept(f.a, revision);
    TF_CHECK(last_status(f.b)->status == TradeStatus::TRADE_ACCEPTED_BY_OTHER);
    f.accept(f.b, revision);

    TF_CHECK(last_status(f.a)->status == TradeStatus::TRADE_COMPLETE);
    TF_CHECK(last_status(f.b)->status == TradeStatus::TRADE_COMPLETE);
    TF_CHECK_EQ(f.ew.inventory->count_item(f.aldara, kBread), 20u);
    TF_CHECK_EQ(f.ew.inventory->count_item(f.aldara, kSword), 0u);
    TF_CHECK_EQ(f.ew.inventory->count_item(f.bran, kSword), 1u);
    TF_CHECK_EQ(f.ew.money().money(f.aldara), 500u);
    TF_CHECK_EQ(f.ew.money().money(f.bran), 10'300u);  // the sum stays the same
    TF_CHECK(!f.trade().is_trading(f.aldara));

    auto& db = f.ew.tw.characters_db();
    TF_CHECK_EQ(count_rows(db, "SELECT COUNT(*) FROM trade_log WHERE result = 'COMPLETE'"), 1);
    TF_CHECK_EQ(count_rows(db, "SELECT a_money FROM trade_log"), 10'000);
    // Both characters were written in the commit's transaction.
    TF_CHECK_EQ(count_rows(db, "SELECT COUNT(*) FROM character_money"), 2);
    TF_CHECK_EQ(count_rows(db, "SELECT COUNT(*) FROM money_ledger WHERE reason = 'TRADE'"), 2);
}

TF_TEST(s11_trade_change_after_accept_clears_both) {  // cases 10 and 11
    TradeFixture f;
    f.ew.inventory->give(f.aldara, kSword, 1);
    f.ew.inventory->give(f.bran, kBread, 20);
    TF_CHECK(f.open());
    f.set_item(f.a, 0, kSword, 1);
    f.ew.tw.advance(std::chrono::milliseconds(2100));
    const std::uint32_t first = last_revision(f.a);
    f.accept(f.a, first);
    f.set_item(f.b, 0, kBread, 5);  // Bran changes his offer after Aldara accepted
    f.ew.tw.advance(std::chrono::milliseconds(2100));
    f.accept(f.b, first + 1);
    TF_CHECK(f.trade().is_trading(f.aldara));  // Aldara's acceptance was cleared: nothing happens
    TF_CHECK_EQ(f.ew.inventory->count_item(f.bran, kSword), 0u);

    f.accept(f.a, first);  // old revision: ignored
    TF_CHECK(f.trade().is_trading(f.aldara));
    f.accept(f.a, first + 1);
    TF_CHECK(!f.trade().is_trading(f.aldara));
    TF_CHECK_EQ(f.ew.inventory->count_item(f.bran, kSword), 1u);
    TF_CHECK_EQ(f.ew.inventory->count_item(f.aldara, kBread), 5u);
}

TF_TEST(s11_trade_accept_locked_two_seconds_after_a_change) {  // case 12
    TradeFixture f;
    f.ew.inventory->give(f.aldara, kSword, 1);
    TF_CHECK(f.open());
    f.set_item(f.a, 0, kSword, 1);
    f.accept(f.b, last_revision(f.b));
    auto status = last_status(f.b);
    TF_CHECK(status && status->reason == TradeReason::TRADE_REASON_ACCEPT_LOCKED);
}

TF_TEST(s11_trade_refuses_bound_and_quest_items) {  // case 14
    TradeFixture f;
    f.ew.inventory->give(f.aldara, kBoundRing, 1);
    f.ew.inventory->give(f.aldara, kQuestItem, 1);
    f.ew.inventory->give(f.aldara, kSword, 1);
    f.ew.items->owned.push_back({.guid = 5, .entry = kSword, .count = 1, .bound = true});  // bound on equip, already worn
    TF_CHECK(f.open());
    for (std::uint32_t entry : {kBoundRing, kQuestItem, kSword}) {
        f.set_item(f.a, 0, entry, 1);
        auto status = last_status(f.a);
        TF_CHECK(status && status->reason == TradeReason::TRADE_REASON_ITEM_BOUND);
    }
    f.set_item(f.a, 1, kBread, 1);  // not owned
    auto status = last_status(f.a);
    TF_CHECK(status && status->reason == TradeReason::TRADE_REASON_ITEM_NOT_FOUND);
    TF_CHECK_EQ(f.trade().locked_count(f.aldara, kSword), 0u);
}

TF_TEST(s11_trade_failure_in_the_middle_changes_nothing) {  // case 15
    TradeFixture f;
    f.ew.inventory->give(f.aldara, kSword, 1);
    f.ew.inventory->give(f.bran, kBread, 20);
    f.ew.money().modify_money(f.aldara, 1000, MoneyReason::gm);
    TF_CHECK(f.open());
    f.set_item(f.a, 0, kSword, 1);
    f.set_money(f.a, 1000);
    f.set_item(f.b, 0, kBread, 20);
    f.ew.tw.advance(std::chrono::milliseconds(2100));
    const std::uint32_t revision = last_revision(f.a);
    f.ew.inventory->fail_adds_after = 1;  // the first add works, the second fails
    f.accept(f.a, revision);
    f.accept(f.b, revision);

    auto status = last_status(f.a);
    TF_CHECK(status && status->status == TradeStatus::TRADE_CANCELLED && status->reason == TradeReason::TRADE_REASON_COMMIT_FAILED);
    f.ew.inventory->fail_adds_after.reset();
    TF_CHECK_EQ(f.ew.inventory->count_item(f.aldara, kSword), 1u);
    TF_CHECK_EQ(f.ew.inventory->count_item(f.aldara, kBread), 0u);
    TF_CHECK_EQ(f.ew.inventory->count_item(f.bran, kBread), 20u);
    TF_CHECK_EQ(f.ew.inventory->count_item(f.bran, kSword), 0u);
    TF_CHECK_EQ(f.ew.money().money(f.aldara), 1000u);
    TF_CHECK(f.ew.money().modify_money(f.aldara, -1000, MoneyReason::vendor_buy));  // nothing left reserved
    TF_CHECK_EQ(count_rows(f.ew.tw.characters_db(), "SELECT COUNT(*) FROM trade_log"), 0);
}

TF_TEST(s11_trade_cancelled_when_moving_away) {  // case 17
    TradeFixture f;
    f.ew.inventory->give(f.aldara, kSword, 1);
    TF_CHECK(f.open());
    f.set_item(f.a, 0, kSword, 1);
    f.bran.position.x = 7.5f;  // 7.5 tiles away
    f.ew.tw.tick();
    auto status = last_status(f.a);
    TF_CHECK(status && status->status == TradeStatus::TRADE_CANCELLED && status->reason == TradeReason::TRADE_REASON_TOO_FAR);
    TF_CHECK(!f.trade().is_trading(f.aldara));
    TF_CHECK_EQ(f.trade().locked_count(f.aldara, kSword), 0u);
}

TF_TEST(s11_trade_rules_to_propose) {  // case 18, R15
    TradeFixture f;
    f.bran.faction = Faction::veil;
    f.a.send(Opcode::CMSG_INITIATE_TRADE, [&](ByteBuffer& p) { p.write_u64(f.bran.guid().raw); });
    f.ew.tw.tick();
    auto status = last_status(f.a);
    TF_CHECK(status && status->reason == TradeReason::TRADE_REASON_OTHER_FACTION);
    TF_CHECK(!f.trade().is_trading(f.bran));

    f.bran.faction = Faction::seal;
    f.a.send(Opcode::CMSG_INITIATE_TRADE, [&](ByteBuffer& p) { p.write_u64(f.bran.guid().raw); });  // too soon
    f.ew.tw.tick();
    status = last_status(f.a);
    TF_CHECK(status && status->reason == TradeReason::TRADE_REASON_RATE_LIMITED);

    f.ew.tw.advance(std::chrono::seconds(3));
    f.ew.combat->fighting.insert(f.bran.guid().raw);
    f.a.send(Opcode::CMSG_INITIATE_TRADE, [&](ByteBuffer& p) { p.write_u64(f.bran.guid().raw); });
    f.ew.tw.tick();
    status = last_status(f.a);
    TF_CHECK(status && status->reason == TradeReason::TRADE_REASON_IN_COMBAT);
}

TF_TEST(s11_trade_cancel_and_inventory_change) {  // R24
    TradeFixture f;
    f.ew.inventory->give(f.aldara, kSword, 1);
    TF_CHECK(f.open());
    f.set_item(f.a, 0, kSword, 1);
    // The sword leaves the bags some other way: the window closes.
    f.ew.inventory->remove_item(f.aldara, kSword, 1);
    auto status = last_status(f.b);
    TF_CHECK(status && status->reason == TradeReason::TRADE_REASON_INVENTORY_CHANGED);

    f.ew.tw.advance(std::chrono::seconds(3));
    TF_CHECK(f.open());
    f.b.send(Opcode::CMSG_CANCEL_TRADE, [&](ByteBuffer& p) { p.write_u64(f.id); });
    f.ew.tw.tick();
    status = last_status(f.a);
    TF_CHECK(status && status->reason == TradeReason::TRADE_REASON_CANCELLED);

    f.ew.tw.advance(std::chrono::seconds(3));
    TF_CHECK(f.open());
    f.ew.tw.advance(std::chrono::seconds(301), std::chrono::seconds(1));  // 5 minutes without changes
    status = last_status(f.a);
    TF_CHECK(status && status->reason == TradeReason::TRADE_REASON_TIMEOUT);
}
