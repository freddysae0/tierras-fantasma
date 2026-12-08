// Reputation (docs/sistemas/16, R35-R42 and cases 8 and 15) with the real data.
#include "game/systems/s16_quests/tests/fakes.hpp"
#include "tests/tf_test.hpp"

using namespace tf;
using namespace tf::s16;
using namespace tf::s16::test;

namespace {
constexpr std::uint32_t kPuertoBorondon = 1, kHondaveta = 2, kTirNaCeo = 3, kAlambique = 4, kGorthul = 5, kSello = 9, kVelo = 10;
}

TF_TEST(s16_reputation_start_values_and_tier_names) {  // R35, R36
    QuestWorld qw;
    auto client = qw.tw.connect();
    Player& dwarf = qw.tw.spawn_player(client, {.name = "Brokk", .race_id = 2, .faction = Faction::seal});
    auto& rep = qw.reputation();
    TF_CHECK_EQ(rep.reputation(dwarf, kHondaveta), 3000);
    TF_CHECK_EQ(rep.reputation(dwarf, kPuertoBorondon), 0);
    TF_CHECK_EQ(rep.reputation(dwarf, kVelo), -6000);
    TF_CHECK_EQ(rep.tier_name(rep.reputation(dwarf, kHondaveta)), std::string("Amigo"));
    TF_CHECK_EQ(rep.tier_name(0), std::string("Neutral"));
    TF_CHECK_EQ(rep.tier_name(-1), std::string("Receloso"));
    TF_CHECK_EQ(rep.tier_name(-6000), std::string("Hostil"));
    TF_CHECK_EQ(rep.tier_name(-6001), std::string("Proscrito"));
    TF_CHECK_EQ(rep.tier_name(20999), std::string("Honrado"));
    TF_CHECK_EQ(rep.tier_name(21000), std::string("Juramentado"));
    TF_CHECK_EQ(rep.tier_name(42999), std::string("Leyenda"));
}

TF_TEST(s16_reputation_spills_over_to_the_other_capitals_once) {  // case 8, R38
    QuestWorld qw;
    auto client = qw.tw.connect();
    Player& dwarf = qw.tw.spawn_player(client, {.name = "Brokk", .race_id = 2, .faction = Faction::seal});
    std::vector<ReputationChanged> changes;
    qw.tw.world().events().subscribe<ReputationChanged>([&](const ReputationChanged& e) { changes.push_back(e); });

    qw.reputation().change(dwarf, kHondaveta, 250, RepSource::quest);
    auto& rep = qw.reputation();
    TF_CHECK_EQ(rep.reputation(dwarf, kHondaveta), 3250);
    TF_CHECK_EQ(rep.reputation(dwarf, kPuertoBorondon), 62);
    TF_CHECK_EQ(rep.reputation(dwarf, kTirNaCeo), 62);
    TF_CHECK_EQ(rep.reputation(dwarf, kAlambique), 62);
    TF_CHECK_EQ(rep.reputation(dwarf, kGorthul), -6000);  // other side: untouched
    TF_CHECK_EQ(changes.size(), 4u);                      // no spillover of the spillover
    TF_CHECK_EQ(client.count(Opcode::SMSG_REPUTATION_UPDATE), 4u);
}

TF_TEST(s16_reputation_caps_and_enemy_major_is_fixed) {  // case 15, R37, R39
    QuestWorld qw;
    auto client = qw.tw.connect();
    Player& human = qw.tw.spawn_player(client, {.name = "Aldara", .race_id = 1, .faction = Faction::seal});
    auto& rep = qw.reputation();
    rep.modify_reputation(human, kSello, 100000);
    TF_CHECK_EQ(rep.reputation(human, kSello), 42999);
    rep.modify_reputation(human, kSello, 1);
    TF_CHECK_EQ(rep.reputation(human, kSello), 42999);
    rep.modify_reputation(human, kSello, -200000);
    TF_CHECK_EQ(rep.reputation(human, kSello), -42000);
    rep.modify_reputation(human, kVelo, 5000);  // R39: the enemy major stays Hostil
    TF_CHECK_EQ(rep.reputation(human, kVelo), -6000);
}

TF_TEST(s16_reputation_from_kills_and_list_on_enter) {  // kill data, R40, R42
    QuestWorld qw("", /*real_content=*/true);
    auto client = qw.tw.connect();
    Player& orc = qw.tw.spawn_player(client, {.name = "Grasha", .race_id = 5, .faction = Faction::veil});
    qw.kill(orc, 4);  // bandit: +5 with the own major faction
    TF_CHECK_EQ(qw.reputation().reputation(orc, kVelo), 5);

    client.send(Opcode::CMSG_SET_WATCHED_FACTION, [](ByteBuffer& b) { b.write_u32(kVelo); });
    qw.tw.tick();
    qw.tw.world().events().publish(PlayerEnteredWorld{orc.guid(), false});
    auto list = client.expect(Opcode::SMSG_REPUTATION_LIST);
    TF_CHECK(list.has_value());
    if (!list) return;
    auto b = payload_of(*list);
    TF_CHECK_EQ(b.read_u32().value_or(0), kVelo);
    TF_CHECK_EQ(b.read_u8().value_or(0), 6u);  // 4 own capitals + both majors; enemy capitals hidden
    bool saw_watched = false;
    for (int i = 0; i < 6; ++i) {
        const auto id = b.read_u32().value_or(0);
        const auto standing = b.read_i32().value_or(0);
        const auto flags = b.read_u8().value_or(0);
        if (id == kVelo) {
            saw_watched = (flags & kRepFlagWatched) != 0;
            TF_CHECK_EQ(standing, 5);
        }
        TF_CHECK(id != kPuertoBorondon);
    }
    TF_CHECK(saw_watched);
}
