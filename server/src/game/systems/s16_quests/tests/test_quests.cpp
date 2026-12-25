// The quest engine (docs/sistemas/16, R5-R27 and its test cases) with the
// fixture quests of server/data/s16_quests/fixtures/.
#include "game/systems/s16_quests/tests/fakes.hpp"
#include "tests/tf_test.hpp"

#include <iostream>

using namespace tf;
using namespace tf::s16;
using namespace tf::s16::test;

namespace {

void send_accept(tf::test::FakeClient& client, const Creature& npc, std::uint32_t quest_id) {
    client.send(Opcode::CMSG_QUESTGIVER_ACCEPT_QUEST, [&](ByteBuffer& b) {
        b.write_u64(npc.guid().raw);
        b.write_u32(quest_id);
    });
}

void send_choose(tf::test::FakeClient& client, const Creature& npc, std::uint32_t quest_id, std::uint8_t choice) {
    client.send(Opcode::CMSG_QUESTGIVER_CHOOSE_REWARD, [&](ByteBuffer& b) {
        b.write_u64(npc.guid().raw);
        b.write_u32(quest_id);
        b.write_u8(choice);
    });
}

const QuestLogEntry* entry_of(QuestWorld& qw, Player& player, std::uint32_t quest_id) {
    return qw.quests().progress(player).find(quest_id);
}

}  // namespace

// ---------------------------------------------------------- templates ---

TF_TEST(s16_templates_invalid_ones_are_disabled) {  // R5, case 21-like
    QuestWorld qw;
    const auto& catalog = qw.quests().catalog();
    TF_CHECK(catalog.find(9001)->enabled);
    TF_CHECK(!catalog.find(9050)->enabled);  // kill target unknown to 08 (first tick)
    TF_CHECK(!catalog.find(9051)->enabled);  // circular chain
    TF_CHECK(!catalog.find(9052)->enabled);
    TF_CHECK(!catalog.find(9053)->enabled);  // count 0
    TF_CHECK_EQ(catalog.find(9001)->title, std::string("Lobos de prueba"));
}

// Each zone writes its quests in its own file: quests.json + quests/*.json, texts too.
TF_TEST(s16_templates_join_the_files_of_their_folder) {
    QuestWorld qw("Quests.TemplatesFile = s16_quests/fixtures/split_quests.json\n"
                  "Quests.TextsFile = s16_quests/fixtures/split_texts.json\n", /*real_content=*/true);
    TF_CHECK(qw.tw.installed_ok());
    const auto& catalog = qw.quests().catalog();
    for (const auto& [id, title] : {std::pair{9001u, "De la base"}, std::pair{9002u, "De una zona"}}) {
        const auto* quest = catalog.find(id);
        TF_CHECK(quest != nullptr && quest->enabled);
        if (quest) TF_CHECK_EQ(quest->title, std::string(title));
    }
}

TF_TEST(s16_templates_real_content_loads_and_is_valid) {  // S10
    // With every system: a quest is checked against the real creatures, items and places.
    tf::test::TestWorld tw({"*"});
    TF_CHECK(tw.installed_ok());
    tw.tick();
    const auto* quests = static_cast<QuestService*>(tw.world().services().get<IQuests>());
    int seal = 0, veil = 0;
    for (const auto* quest : quests->catalog().all()) {
        if (!quest->enabled) std::cout << "    quest " << quest->id << " is off\n";
        TF_CHECK(quest->enabled);
        TF_CHECK(!quest->title.empty());
        if (quest->side == Faction::seal) ++seal;
        if (quest->side == Faction::veil) ++veil;
    }
    TF_CHECK(seal >= 3);
    TF_CHECK(veil >= 3);
}

// ---------------------------------------------------- offer and accept ---

TF_TEST(s16_accept_hello_lists_and_accepts) {  // R6, R7, R8
    QuestWorld qw;
    auto client = qw.tw.connect();
    Player& player = qw.tw.spawn_player(client);
    Creature& giver = qw.npc(kGiver);

    TF_CHECK(qw.quests().giver_status(player, kGiver) == QuestGiverStatus::QUESTGIVER_AVAILABLE);
    client.send(Opcode::CMSG_QUESTGIVER_HELLO, [&](ByteBuffer& b) { b.write_u64(giver.guid().raw); });
    qw.tw.tick();
    auto list = client.expect(Opcode::SMSG_QUESTGIVER_QUEST_LIST);
    TF_CHECK(list.has_value());
    if (list) {
        auto b = payload_of(*list);
        TF_CHECK_EQ(b.read_u64().value_or(0), giver.guid().raw);
        TF_CHECK_EQ(b.read_string().value_or(""), std::string("Hola, viajero."));
        const auto count = b.read_u8().value_or(0);
        bool has_9001 = false, has_9002 = false, has_9013 = false;
        for (int i = 0; i < count; ++i) {
            const auto id = b.read_u32().value_or(0);
            b.read_string();
            b.read_u8();
            has_9001 |= id == 9001;
            has_9002 |= id == 9002;
            has_9013 |= id == 9013;
        }
        TF_CHECK(has_9001);
        TF_CHECK(!has_9002);  // needs 9001 first
        TF_CHECK(!has_9013);  // level 10 and Velo
    }

    send_accept(client, giver, 9001);
    qw.tw.tick();
    auto result = client.expect(Opcode::SMSG_QUEST_RESULT);
    TF_CHECK(result && result_of(*result) == QuestResult::QUEST_RESULT_ACCEPTED);
    TF_CHECK(qw.quests().has_quest(player, 9001));
    TF_CHECK(qw.quests().giver_status(player, kGiver) == QuestGiverStatus::QUESTGIVER_AVAILABLE);  // others still available

    send_accept(client, giver, 9001);  // twice
    qw.tw.tick();
    result = client.expect(Opcode::SMSG_QUEST_RESULT);
    TF_CHECK(result && result_of(*result) == QuestResult::QUEST_RESULT_ALREADY_HAS);
}

TF_TEST(s16_accept_rejected_when_too_far_or_not_eligible) {  // case 18, R6
    QuestWorld qw;
    auto client = qw.tw.connect();
    Player& player = qw.tw.spawn_player(client);
    Creature& far = qw.npc(kGiver, 10.0f, 0.0f);
    TF_CHECK(qw.quests().accept(player, far, 9001) == QuestResult::QUEST_RESULT_TOO_FAR);
    Creature& near = qw.npc(kGiver);
    TF_CHECK(qw.quests().accept(player, near, 9002) == QuestResult::QUEST_RESULT_NOT_ELIGIBLE);  // chain
    TF_CHECK(qw.quests().accept(player, near, 9013) == QuestResult::QUEST_RESULT_NOT_ELIGIBLE);  // level, side
    TF_CHECK(qw.quests().accept(player, near, 9012) == QuestResult::QUEST_RESULT_NOT_ELIGIBLE);  // reputation
    qw.reputation().change(player, 2, 3000, RepSource::other);
    TF_CHECK(qw.quests().accept(player, near, 9012) == QuestResult::QUEST_RESULT_ACCEPTED);
    TF_CHECK(qw.quests().accept(player, near, 9050) == QuestResult::QUEST_RESULT_UNKNOWN_QUEST);  // disabled
    Creature& ender = qw.npc(kEnder);
    TF_CHECK(qw.quests().accept(player, ender, 9004) == QuestResult::QUEST_RESULT_NOT_ELIGIBLE);  // not its giver
}

TF_TEST(s16_accept_log_full) {  // case 9, R9
    QuestWorld qw("Quests.LogSize = 2\n");
    auto client = qw.tw.connect();
    Player& player = qw.tw.spawn_player(client);
    Creature& giver = qw.npc(kGiver);
    TF_CHECK(qw.quests().accept(player, giver, 9001) == QuestResult::QUEST_RESULT_ACCEPTED);
    TF_CHECK(qw.quests().accept(player, giver, 9006) == QuestResult::QUEST_RESULT_ACCEPTED);
    TF_CHECK(qw.quests().accept(player, giver, 9007) == QuestResult::QUEST_RESULT_LOG_FULL);
    TF_CHECK_EQ(entry_of(qw, player, 9006)->slot, 1u);
}

TF_TEST(s16_accept_abandon_destroys_start_items_never_two) {  // case 20, R11
    QuestWorld qw;
    auto client = qw.tw.connect();
    Player& player = qw.tw.spawn_player(client);
    Creature& giver = qw.npc(kGiver);
    TF_CHECK(qw.quests().accept(player, giver, 9007) == QuestResult::QUEST_RESULT_ACCEPTED);
    TF_CHECK_EQ(qw.inventory->count_item(player, kQuestItem), 1u);
    const auto slot = entry_of(qw, player, 9007)->slot;
    client.send(Opcode::CMSG_QUESTLOG_REMOVE_QUEST, [&](ByteBuffer& b) { b.write_u8(slot); });
    qw.tw.tick();
    TF_CHECK(!qw.quests().has_quest(player, 9007));
    TF_CHECK_EQ(qw.inventory->count_item(player, kQuestItem), 0u);
    TF_CHECK(qw.quests().accept(player, giver, 9007) == QuestResult::QUEST_RESULT_ACCEPTED);
    TF_CHECK_EQ(qw.inventory->count_item(player, kQuestItem), 1u);
}

TF_TEST(s16_accept_exclusive_group) {  // case 7
    QuestWorld qw;
    auto client = qw.tw.connect();
    Player& player = qw.tw.spawn_player(client);
    Creature& giver = qw.npc(kGiver);
    TF_CHECK(qw.quests().accept(player, giver, 9004) == QuestResult::QUEST_RESULT_ACCEPTED);
    TF_CHECK(qw.quests().accept(player, giver, 9005) == QuestResult::QUEST_RESULT_NOT_ELIGIBLE);
}

// ------------------------------------------------------------ progress ---

TF_TEST(s16_progress_kill_counts_up_to_the_required) {  // case 1, R12, R18
    QuestWorld qw;
    auto client = qw.tw.connect();
    Player& player = qw.tw.spawn_player(client);
    Creature& giver = qw.npc(kGiver);
    qw.quests().accept(player, giver, 9001);
    client.take_received();
    qw.kill(player, kWolf, 9);
    TF_CHECK_EQ(entry_of(qw, player, 9001)->progress[0], 8u);
    TF_CHECK(entry_of(qw, player, 9001)->status == QuestState::QUEST_COMPLETE);
    TF_CHECK_EQ(client.count(Opcode::SMSG_QUESTUPDATE_PROGRESS), 8u);
    TF_CHECK_EQ(client.count(Opcode::SMSG_QUESTUPDATE_COMPLETE), 1u);
    TF_CHECK(qw.quests().giver_status(player, kGiver) == QuestGiverStatus::QUESTGIVER_REWARD_READY);
}

TF_TEST(s16_progress_group_kill_within_40_tiles) {  // R12
    QuestWorld qw;
    auto social = std::make_shared<FakeSocial>();
    qw.tw.world().services().provide<ISocial>(social);
    auto c1 = qw.tw.connect();
    auto c2 = qw.tw.connect();
    auto c3 = qw.tw.connect();
    Player& tapper = qw.tw.spawn_player(c1, {.name = "Uno"});
    Player& near = qw.tw.spawn_player(c2, {.name = "Dos", .position = {0, 10.0f, 0.0f}});
    Player& far = qw.tw.spawn_player(c3, {.name = "Tres", .position = {0, 100.0f, 0.0f}});
    social->members = {tapper.guid().raw, near.guid().raw, far.guid().raw};
    for (Player* p : {&tapper, &near, &far}) {
        Creature& giver = qw.npc(kGiver, p->position.x + 1.0f, 0.0f);
        qw.quests().accept(*p, giver, 9001);
    }
    qw.kill(tapper, kWolf);
    TF_CHECK_EQ(entry_of(qw, tapper, 9001)->progress[0], 1u);
    TF_CHECK_EQ(entry_of(qw, near, 9001)->progress[0], 1u);
    TF_CHECK_EQ(entry_of(qw, far, 9001)->progress[0], 0u);
}

TF_TEST(s16_progress_collect_starts_with_carried_and_goes_down) {  // case 2, R10, R13
    QuestWorld qw;
    auto client = qw.tw.connect();
    Player& player = qw.tw.spawn_player(client);
    Creature& giver = qw.npc(kGiver);
    qw.quests().progress(player).rewarded[9001] = 1;  // chain done
    qw.inventory->add_item(player, kHerb, 2, false);
    TF_CHECK(qw.quests().accept(player, giver, 9002) == QuestResult::QUEST_RESULT_ACCEPTED);
    TF_CHECK_EQ(entry_of(qw, player, 9002)->progress[0], 2u);
    qw.inventory->remove_item(player, kHerb, 1);
    TF_CHECK_EQ(entry_of(qw, player, 9002)->progress[0], 1u);
    qw.inventory->add_item(player, kHerb, 10, false);
    TF_CHECK_EQ(entry_of(qw, player, 9002)->progress[0], 5u);
    TF_CHECK(entry_of(qw, player, 9002)->status == QuestState::QUEST_COMPLETE);
    qw.inventory->remove_item(player, kHerb, 7);  // 4 left: back to incomplete
    TF_CHECK(entry_of(qw, player, 9002)->status == QuestState::QUEST_INCOMPLETE);
}

TF_TEST(s16_progress_explore_and_talk) {  // case 4, R15, R17
    QuestWorld qw;
    auto client = qw.tw.connect();
    Player& player = qw.tw.spawn_player(client);
    Creature& ender = qw.npc(kEnder);
    Creature& talker = qw.npc(kTalkNpc, -1.0f, 0.0f);
    qw.quests().progress(player).rewarded[9001] = 1;
    qw.quests().progress(player).rewarded[9002] = 1;
    TF_CHECK(qw.quests().accept(player, ender, 9003) == QuestResult::QUEST_RESULT_ACCEPTED);
    qw.tw.world().events().publish(RegionDiscovered{player.guid(), 76, 1});  // another region
    TF_CHECK_EQ(entry_of(qw, player, 9003)->progress[0], 0u);
    qw.tw.world().events().publish(RegionDiscovered{player.guid(), 77, 1});
    TF_CHECK_EQ(entry_of(qw, player, 9003)->progress[0], 1u);
    client.send(Opcode::CMSG_QUESTGIVER_HELLO, [&](ByteBuffer& b) { b.write_u64(talker.guid().raw); });
    qw.tw.tick();
    TF_CHECK(entry_of(qw, player, 9003)->status == QuestState::QUEST_COMPLETE);
}

TF_TEST(s16_progress_time_limit_fails_the_quest) {  // case 12, R19
    QuestWorld qw;
    auto client = qw.tw.connect();
    Player& player = qw.tw.spawn_player(client);
    Creature& giver = qw.npc(kGiver);
    qw.quests().accept(player, giver, 9006);
    qw.tw.advance(std::chrono::seconds(590), std::chrono::seconds(10));
    TF_CHECK(entry_of(qw, player, 9006)->status == QuestState::QUEST_INCOMPLETE);
    qw.tw.advance(std::chrono::seconds(20), std::chrono::seconds(10));
    TF_CHECK(entry_of(qw, player, 9006)->status == QuestState::QUEST_FAILED);
    TF_CHECK_EQ(client.count(Opcode::SMSG_QUESTUPDATE_FAILED), 1u);
    qw.kill(player, kWolf);  // a failed quest does not progress
    TF_CHECK_EQ(entry_of(qw, player, 9006)->progress[0], 0u);
}

// -------------------------------------------------------------- reward ---

TF_TEST(s16_reward_gives_everything_once) {  // R21-R27, case 17
    QuestWorld qw;
    auto loot = std::make_shared<FakeLoot>();
    qw.tw.world().services().provide<ILoot>(loot);
    auto client = qw.tw.connect();
    Player& player = qw.tw.spawn_player(client, {.level = 5});
    Creature& giver = qw.npc(kGiver);
    std::vector<QuestCompleted> completed;
    qw.tw.world().events().subscribe<QuestCompleted>([&](const QuestCompleted& e) { completed.push_back(e); });
    qw.quests().accept(player, giver, 9001);
    qw.kill(player, kWolf, 8);
    client.take_received();

    client.send(Opcode::CMSG_QUESTGIVER_COMPLETE_QUEST, [&](ByteBuffer& b) {
        b.write_u64(giver.guid().raw);
        b.write_u32(9001);
    });
    send_choose(client, giver, 9001, 2);
    send_choose(client, giver, 9001, 2);  // second packet: nothing more
    qw.tw.tick();
    TF_CHECK(client.expect(Opcode::SMSG_QUESTGIVER_OFFER_REWARD).has_value());
    TF_CHECK_EQ(client.count(Opcode::SMSG_QUEST_REWARD), 1u);
    TF_CHECK_EQ(qw.experience->granted, 1000u);
    TF_CHECK_EQ(qw.money->total, 500u);
    TF_CHECK_EQ(loot->granted[9403], 1u);
    TF_CHECK_EQ(loot->granted.size(), 1u);
    TF_CHECK_EQ(qw.reputation().reputation(player, 2), 250);
    TF_CHECK(qw.quests().is_quest_complete(player, 9001));
    TF_CHECK(!qw.quests().has_quest(player, 9001));
    TF_CHECK_EQ(completed.size(), 1u);
    auto second = client.expect(Opcode::SMSG_QUEST_RESULT);
    TF_CHECK(second && result_of(*second) == QuestResult::QUEST_RESULT_ALREADY_DONE);
    TF_CHECK(qw.quests().accept(player, giver, 9001) == QuestResult::QUEST_RESULT_ALREADY_DONE);  // R27
    TF_CHECK(client.expect(Opcode::SMSG_QUEST_DETAILS).has_value());  // chain: 9002 offered by the same NPC
}

TF_TEST(s16_reward_invalid_choice_and_full_inventory_change_nothing) {  // cases 10, 11, R23, R24
    QuestWorld qw;
    auto client = qw.tw.connect();
    Player& player = qw.tw.spawn_player(client);
    Creature& giver = qw.npc(kGiver);
    qw.quests().accept(player, giver, 9001);
    qw.kill(player, kWolf, 8);
    TF_CHECK(qw.quests().turn_in(player, giver, 9001, 6) == QuestResult::QUEST_RESULT_INVALID_CHOICE);
    qw.inventory->full = true;
    TF_CHECK(qw.quests().turn_in(player, giver, 9001, 0) == QuestResult::QUEST_RESULT_INVENTORY_FULL);
    TF_CHECK_EQ(qw.experience->granted, 0u);
    TF_CHECK_EQ(qw.money->total, 0u);
    TF_CHECK(qw.quests().has_quest(player, 9001));
    qw.inventory->full = false;
    TF_CHECK(qw.quests().turn_in(player, giver, 9001, 5) == QuestResult::QUEST_RESULT_ACCEPTED);
    TF_CHECK_EQ(qw.inventory->count_item(player, 9406), 1u);  // no ILoot: straight to the bags
}

TF_TEST(s16_reward_not_complete_or_too_far) {  // R21, case 18
    QuestWorld qw;
    auto client = qw.tw.connect();
    Player& player = qw.tw.spawn_player(client);
    Creature& giver = qw.npc(kGiver);
    qw.quests().accept(player, giver, 9001);
    TF_CHECK(qw.quests().turn_in(player, giver, 9001, 0) == QuestResult::QUEST_RESULT_NOT_COMPLETE);
    qw.kill(player, kWolf, 8);
    Creature& far = qw.npc(kGiver, 10.0f, 0.0f);
    TF_CHECK(qw.quests().turn_in(player, far, 9001, 0) == QuestResult::QUEST_RESULT_TOO_FAR);
}

TF_TEST(s16_reward_collect_items_taken_with_the_reward) {  // case 3, R14
    QuestWorld qw;
    auto client = qw.tw.connect();
    Player& player = qw.tw.spawn_player(client);
    Creature& giver = qw.npc(kGiver);
    Creature& ender = qw.npc(kEnder);
    qw.quests().progress(player).rewarded[9001] = 1;
    qw.quests().accept(player, giver, 9002);
    qw.inventory->add_item(player, kHerb, 6, false);
    TF_CHECK(qw.quests().turn_in(player, ender, 9002, 0) == QuestResult::QUEST_RESULT_ACCEPTED);
    TF_CHECK_EQ(qw.inventory->count_item(player, kHerb), 1u);
    TF_CHECK_EQ(qw.inventory->count_item(player, 9401), 1u);
}

TF_TEST(s16_reward_xp_scales_with_the_level_gap) {  // case 16, R26
    QuestWorld qw;
    const auto& quest = *qw.quests().catalog().find(9001);  // level 5, 1000 xp
    TF_CHECK_EQ(qw.quests().scaled_xp(quest, 10), 1000u);
    TF_CHECK_EQ(qw.quests().scaled_xp(quest, 11), 800u);
    TF_CHECK_EQ(qw.quests().scaled_xp(quest, 12), 600u);
    TF_CHECK_EQ(qw.quests().scaled_xp(quest, 13), 400u);
    TF_CHECK_EQ(qw.quests().scaled_xp(quest, 14), 200u);
    TF_CHECK_EQ(qw.quests().scaled_xp(quest, 15), 100u);
    TF_CHECK_EQ(qw.quests().scaled_xp(quest, 30), 100u);
}

// -------------------------------------------------------- chain, daily ---

TF_TEST(s16_chain_third_needs_the_second) {  // case 6
    QuestWorld qw;
    auto client = qw.tw.connect();
    Player& player = qw.tw.spawn_player(client);
    Creature& ender = qw.npc(kEnder);
    qw.quests().progress(player).rewarded[9001] = 1;
    TF_CHECK(qw.quests().accept(player, ender, 9003) == QuestResult::QUEST_RESULT_NOT_ELIGIBLE);
    qw.quests().progress(player).rewarded[9002] = 1;
    TF_CHECK(qw.quests().accept(player, ender, 9003) == QuestResult::QUEST_RESULT_ACCEPTED);
}

TF_TEST(s16_chain_daily_repeats_after_the_reset) {
    QuestWorld qw;
    auto client = qw.tw.connect();
    Player& player = qw.tw.spawn_player(client);
    Creature& giver = qw.npc(kGiver);
    TF_CHECK(qw.quests().accept(player, giver, 9008) == QuestResult::QUEST_RESULT_ACCEPTED);
    qw.kill(player, kWolf);
    TF_CHECK(qw.quests().turn_in(player, giver, 9008, 0) == QuestResult::QUEST_RESULT_ACCEPTED);
    TF_CHECK(qw.quests().accept(player, giver, 9008) == QuestResult::QUEST_RESULT_ALREADY_DONE);
    qw.tw.advance(std::chrono::hours(25), std::chrono::hours(1));
    TF_CHECK(qw.quests().accept(player, giver, 9008) == QuestResult::QUEST_RESULT_ACCEPTED);
}
