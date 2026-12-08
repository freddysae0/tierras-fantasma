// ILoot::grant (docs/sistemas/12-botin.md; used by 16 and 18): what fits goes
// to the bags, the rest by system mail (11) or to the pending box, which is
// saved with the character and delivered when there is room.
#include "game/systems/s12_loot/tests/s12_fakes.hpp"

using namespace tf;
using namespace tf::test;
using namespace tf::test::s12;

TF_TEST(loot_grant_stores_items_and_money_and_publishes_item_looted) {
    Fixture f;
    auto client = f.tw.connect();
    auto& player = f.tw.spawn_player(client, {.name = "Aldara"});
    auto* loot = f.tw.world().services().get<ILoot>();
    TF_CHECK(loot != nullptr);
    loot->grant(player, {{417, 3}, {304, 1}}, 250);
    TF_CHECK_EQ(f.inventory->count_item(player, 417), 3u);
    TF_CHECK_EQ(f.inventory->count_item(player, 304), 1u);
    TF_CHECK_EQ(f.money->money(player), std::uint64_t(250));
    TF_CHECK_EQ(f.looted.size(), std::size_t(2));
    TF_CHECK_EQ(loot->pending_count(player), std::size_t(0));
    TF_CHECK_EQ(client.count(Opcode::SMSG_LOOT_PENDING), std::size_t(0));
}

TF_TEST(loot_grant_with_full_bags_uses_system_mail_when_11_has_it) {
    Fixture f;
    auto mail = std::make_shared<FakeMail>();
    f.tw.world().services().provide<IMail>(mail);
    auto client = f.tw.connect();
    auto& player = f.tw.spawn_player(client, {.name = "Aldara"});
    f.inventory->capacity[player.guid().raw] = 2;
    std::vector<LootItem> many{{417, 5}};
    for (std::uint32_t item = 600; item < 613; ++item) many.push_back({item, 1});  // 13 more: two letters
    f.service().grant(player, many, 0);
    TF_CHECK_EQ(f.inventory->count_item(player, 417), 2u);
    TF_CHECK_EQ(mail->letters.size(), std::size_t(2));
    if (!mail->letters.empty()) {
        TF_CHECK(mail->letters[0].receiver == player.guid());
        TF_CHECK_EQ(mail->letters[0].items.size(), std::size_t(12));
        TF_CHECK_EQ(mail->letters[0].items[0].item_entry, 417u);
        TF_CHECK_EQ(mail->letters[0].items[0].count, 3u);
    }
    TF_CHECK_EQ(f.service().pending_count(player), std::size_t(0));
    TF_CHECK_EQ(client.count(Opcode::SMSG_LOOT_PENDING), std::size_t(0));
}

TF_TEST(loot_grant_without_mail_keeps_a_pending_box_delivered_when_there_is_room) {
    Fixture f;
    auto client = f.tw.connect();
    auto& player = f.tw.spawn_player(client, {.name = "Aldara"});
    f.inventory->capacity[player.guid().raw] = 2;
    f.service().grant(player, {{417, 5}}, 0);
    TF_CHECK_EQ(f.inventory->count_item(player, 417), 2u);
    TF_CHECK_EQ(f.service().pending_count(player), std::size_t(1));
    auto notice = first(client, Opcode::SMSG_LOOT_PENDING);
    TF_CHECK_EQ(notice.payload.read_u32().value_or(0), 1u);

    f.tw.advance(std::chrono::milliseconds(f.service().config().pending_retry_ms));  // still full
    TF_CHECK_EQ(f.service().pending_count(player), std::size_t(1));

    f.inventory->capacity[player.guid().raw] = 10;  // room now
    f.tw.advance(std::chrono::milliseconds(f.service().config().pending_retry_ms + 100));
    TF_CHECK_EQ(f.inventory->count_item(player, 417), 5u);
    TF_CHECK_EQ(f.service().pending_count(player), std::size_t(0));
}

TF_TEST(loot_grant_pending_box_survives_save_and_load) {
    Fixture f;
    f.tw.world().services().provide<IMoney>(std::shared_ptr<IMoney>());  // no 11 at all: money waits too
    auto client = f.tw.connect();
    auto& player = f.tw.spawn_player(client, {.name = "Aldara"});
    f.inventory->capacity[player.guid().raw] = 0;
    f.service().grant(player, {{417, 4}, {304, 2}}, 90);
    TF_CHECK_EQ(f.service().pending_count(player), std::size_t(3));

    bool saved = false;
    f.tw.world().characters().save(player, [&](bool ok) { saved = ok; });
    TF_CHECK(saved);
    auto count = f.tw.characters_db().prepare("SELECT COUNT(*), SUM(money) FROM character_loot_pending");
    TF_CHECK(count.step());
    TF_CHECK_EQ(count.column_int(0), std::int64_t(3));
    TF_CHECK_EQ(count.column_int(1), std::int64_t(90));

    player.remove<loot::PendingRewards>();
    std::vector<CharacterPart::Apply> applies;
    f.tw.world().characters().load(player.guid(), [&](bool ok, std::vector<CharacterPart::Apply> a) {
        TF_CHECK(ok);
        applies = std::move(a);
    });
    for (auto& apply : applies) apply(player);
    const auto* pending = player.get<loot::PendingRewards>();
    TF_CHECK(pending != nullptr);
    if (pending) {
        TF_CHECK_EQ(pending->items.size(), std::size_t(2));
        TF_CHECK_EQ(pending->money, std::uint64_t(90));
    }

    // Entering the world delivers what fits.
    f.inventory->capacity[player.guid().raw] = 100;
    f.tw.world().events().publish(PlayerEnteredWorld{player.guid(), false});
    TF_CHECK_EQ(f.inventory->count_item(player, 417), 4u);
    TF_CHECK_EQ(f.inventory->count_item(player, 304), 2u);
    TF_CHECK_EQ(f.service().pending_count(player), std::size_t(1));  // the money still waits for 11
}

TF_TEST(loot_roll_is_deterministic_for_breaches_and_never_gives_quest_items) {
    Fixture f;
    auto* loot = f.tw.world().services().get<ILoot>();
    const auto a = loot->roll(1803, 123456);
    const auto b = loot->roll(1803, 123456);
    TF_CHECK_EQ(a.size(), b.size());
    for (std::size_t i = 0; i < a.size() && i < b.size(); ++i) TF_CHECK(a[i].item_id == b[i].item_id && a[i].count == b[i].count);
    TF_CHECK_EQ(loot->roll(kTestTable, 1).size(), std::size_t(2));  // 950 needs quest 77
}
