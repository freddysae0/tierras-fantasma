// Breach tasks (docs/sistemas/16, R30-R33, cases 13, 14 and 22) and the
// persistence of quests and reputation (CharacterPart).
#include "game/core/contracts/s18_breaches.hpp"
#include "game/systems/s16_quests/tests/fakes.hpp"
#include "tests/tf_test.hpp"

using namespace tf;
using namespace tf::s16;
using namespace tf::s16::test;

namespace {

void finish_task(QuestWorld& qw, Player& player, const Creature& giver, std::uint32_t quest_id) {
    qw.quests().accept(player, giver, quest_id);
    qw.kill(player, kWolf);
    qw.quests().turn_in(player, giver, quest_id, 0);
}

class FakeBreaches final : public IBreaches {
public:
    std::vector<BreachInfo> brechas() const override { return {}; }
    Faction owner(std::uint32_t) const override { return Faction::seal; }
    std::uint32_t current_battle_id() const override { return battle; }
    void replay_battle(std::uint32_t, std::function<void(bool, bool)> done) override { done(false, false); }
    std::uint32_t battle = 40;
};

}  // namespace

TF_TEST(s16_brecha_two_tasks_per_cycle) {  // case 13, R30
    QuestWorld qw;
    auto client = qw.tw.connect();
    Player& player = qw.tw.spawn_player(client);
    Creature& giver = qw.npc(kGiver);
    TF_CHECK(qw.quests().accept(player, giver, 9009) == QuestResult::QUEST_RESULT_ACCEPTED);
    TF_CHECK(qw.quests().accept(player, giver, 9010) == QuestResult::QUEST_RESULT_ACCEPTED);
    TF_CHECK(qw.quests().accept(player, giver, 9011) == QuestResult::QUEST_RESULT_BRECHA_LIMIT);
    qw.kill(player, kWolf);
    TF_CHECK(qw.quests().turn_in(player, giver, 9009, 0) == QuestResult::QUEST_RESULT_ACCEPTED);
    TF_CHECK(qw.quests().accept(player, giver, 9011) == QuestResult::QUEST_RESULT_BRECHA_LIMIT);  // 1 done + 1 active
    TF_CHECK_EQ(qw.reputation().reputation(player, 9), 50);
}

TF_TEST(s16_brecha_tasks_expire_with_the_cycle) {  // case 14, R31
    QuestWorld qw;
    auto breaches = std::make_shared<FakeBreaches>();
    qw.tw.world().services().provide<IBreaches>(breaches);
    auto client = qw.tw.connect();
    Player& player = qw.tw.spawn_player(client);
    Creature& giver = qw.npc(kGiver);
    finish_task(qw, player, giver, 9009);
    TF_CHECK(qw.quests().accept(player, giver, 9010) == QuestResult::QUEST_RESULT_ACCEPTED);
    TF_CHECK(qw.quests().accept(player, giver, 9011) == QuestResult::QUEST_RESULT_BRECHA_LIMIT);
    breaches->battle = 41;  // next cycle
    qw.tw.advance(std::chrono::seconds(2));
    TF_CHECK(!qw.quests().has_quest(player, 9010));
    auto failed = client.expect(Opcode::SMSG_QUESTUPDATE_FAILED);
    TF_CHECK(failed.has_value());
    if (failed) {
        auto b = payload_of(*failed);
        TF_CHECK_EQ(b.read_u32().value_or(0), 9010u);
        TF_CHECK_EQ(b.read_u8().value_or(0), static_cast<std::uint8_t>(QuestFailReason::QUEST_FAIL_CYCLE_ENDED));
    }
    TF_CHECK(qw.quests().accept(player, giver, 9011) == QuestResult::QUEST_RESULT_ACCEPTED);
    TF_CHECK(qw.quests().accept(player, giver, 9009) == QuestResult::QUEST_RESULT_ACCEPTED);
}

TF_TEST(s16_brecha_preparation_is_capped_with_diminishing_returns) {  // case 22, R33
    QuestWorld qw;
    auto breaches = std::make_shared<FakeBreaches>();
    qw.tw.world().services().provide<IBreaches>(breaches);
    Creature& giver = qw.npc(kGiver);
    float last = 0.0f;
    for (int i = 0; i < 12; ++i) {
        auto client = qw.tw.connect();
        Player& player = qw.tw.spawn_player(client, {.name = "Jugador" + std::to_string(i)});
        finish_task(qw, player, giver, 9009);
        const float now = qw.quests().brecha_preparation_pct(40, 3, Faction::seal);
        TF_CHECK(now > last || now >= 10.0f - 0.001f);
        if (i > 0) TF_CHECK(now - last <= 6.0f);
        last = now;
    }
    TF_CHECK(last <= 10.0f);
    TF_CHECK(last > 9.0f);
    TF_CHECK_EQ(qw.quests().brecha_preparation_pct(40, 3, Faction::veil), 0.0f);
    TF_CHECK_EQ(qw.quests().brecha_preparation_pct(41, 3, Faction::seal), 0.0f);

    // Stored for 18 and loaded again at startup.
    auto q = qw.tw.characters_db().prepare("SELECT points FROM brecha_preparation WHERE cycle_id = 40 AND brecha_id = 3 AND side = 1");
    TF_CHECK(q.step());
    if (q.column_is_null(0)) return;
    TF_CHECK(std::abs(q.column_double(0) - static_cast<double>(last)) < 0.001);
}

TF_TEST(s16_persist_quests_and_reputation_round_trip) {  // S8
    QuestWorld qw;
    auto client = qw.tw.connect();
    Player& player = qw.tw.spawn_player(client, {.name = "Aldara", .race_id = 1});
    Creature& giver = qw.npc(kGiver);
    qw.quests().accept(player, giver, 9008);
    qw.kill(player, kWolf);
    qw.quests().turn_in(player, giver, 9008, 0);
    qw.quests().accept(player, giver, 9001);
    qw.quests().accept(player, giver, 9006);
    qw.kill(player, kWolf, 3);
    qw.reputation().change(player, 1, 500, RepSource::quest);
    client.send(Opcode::CMSG_SET_WATCHED_FACTION, [](ByteBuffer& b) { b.write_u32(1); });
    qw.tw.tick();

    bool saved = false;
    qw.tw.world().characters().save(player, [&](bool ok) { saved = ok; });
    qw.tw.tick();
    TF_CHECK(saved);

    Player copy(player.guid());
    copy.race_id = 1;
    copy.faction = Faction::seal;
    bool loaded = false;
    qw.tw.world().characters().load(player.guid(), [&](bool ok, std::vector<CharacterPart::Apply> applies) {
        loaded = ok;
        for (auto& apply : applies) apply(copy);
    });
    qw.tw.tick();
    TF_CHECK(loaded);
    const auto& state = qw.quests().progress(copy);
    TF_CHECK_EQ(state.log.size(), 2u);
    const auto* wolves = state.find(9001);
    TF_CHECK(wolves != nullptr);
    if (wolves) TF_CHECK_EQ(wolves->progress[0], 3u);
    const auto* timed = state.find(9006);
    TF_CHECK(timed != nullptr);
    if (timed) {
        TF_CHECK(timed->expires_at > 0);
        TF_CHECK(timed->status == QuestState::QUEST_COMPLETE);
    }
    TF_CHECK(state.rewarded.contains(9008));
    TF_CHECK(state.daily.contains(9008));
    TF_CHECK_EQ(qw.reputation().reputation(copy, 1), 3500);
    TF_CHECK_EQ(qw.reputation().reputation(copy, 2), 125);
    TF_CHECK_EQ(qw.reputation().state(copy).watched, 1u);
}

TF_TEST(s16_persist_log_sent_on_enter_world) {  // S9: SMSG_QUEST_LOG
    QuestWorld qw;
    auto client = qw.tw.connect();
    Player& player = qw.tw.spawn_player(client);
    Creature& giver = qw.npc(kGiver);
    qw.quests().accept(player, giver, 9001);
    qw.kill(player, kWolf, 2);
    client.take_received();
    qw.tw.world().events().publish(PlayerEnteredWorld{player.guid(), false});
    auto log = client.expect(Opcode::SMSG_QUEST_LOG);
    TF_CHECK(log.has_value());
    if (!log) return;
    auto b = payload_of(*log);
    TF_CHECK_EQ(b.read_u8().value_or(0), 20u);
    TF_CHECK_EQ(b.read_u8().value_or(0), 1u);
    TF_CHECK_EQ(b.read_u8().value_or(9), 0u);       // slot
    TF_CHECK_EQ(b.read_u32().value_or(0), 9001u);   // quest
    TF_CHECK_EQ(b.read_string().value_or(""), std::string("Lobos de prueba"));
    TF_CHECK_EQ(b.read_u8().value_or(9), 0u);       // incomplete
    TF_CHECK_EQ(b.read_u32().value_or(9), 0u);      // no time limit
    TF_CHECK_EQ(b.read_u16().value_or(0), 2u);
    TF_CHECK(client.expect(Opcode::SMSG_REPUTATION_LIST).has_value());
}
