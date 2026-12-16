// What a ghost says nearby is only heard by other ghosts (07, R6; 14, R4-R6).
#include "game/core/contracts/s07_death.hpp"
#include "game/systems/s14_chat/tests/chat_fixture.hpp"
#include "tests/tf_test.hpp"

#include <set>

using namespace tf;
using namespace tf::s14::test;
using tf::test::TestWorld;

namespace {

class FakeDeath final : public IDeath {
public:
    std::set<std::uint64_t> ghosts;
    void kill_player(Player&, ObjectGuid) override {}
    bool is_ghost(const Player& p) const override { return ghosts.contains(p.guid().raw); }
    void resurrect(Player&, float) override {}
};

}  // namespace

TF_TEST(chat_the_living_do_not_hear_a_ghost_nearby) {
    TestWorld tw({"s14_chat"});
    auto death = std::make_shared<FakeDeath>();
    tw.world().services().provide<IDeath>(death);
    auto a = tw.connect();
    auto b = tw.connect();
    auto c = tw.connect();
    Player& ghost = tw.spawn_player(a, {.name = "Aldara", .position = at(10)});
    tw.spawn_player(b, {.name = "Bran", .position = at(12), .account_id = 2});
    Player& other_ghost = tw.spawn_player(c, {.name = "Ciro", .position = at(14), .account_id = 3});
    death->ghosts = {ghost.guid().raw, other_ghost.guid().raw};

    int n = 0;
    for (const auto type : {ChatMsgType::CHAT_MSG_SAY, ChatMsgType::CHAT_MSG_YELL, ChatMsgType::CHAT_MSG_EMOTE}) {
        send_chat(a, type, "Mensaje " + std::to_string(++n));
        tw.advance(std::chrono::milliseconds(1500));
    }
    TF_CHECK_EQ(a.count(Opcode::SMSG_MESSAGECHAT), 3u);  // it reads its own words
    TF_CHECK_EQ(b.count(Opcode::SMSG_MESSAGECHAT), 0u);
    TF_CHECK_EQ(c.count(Opcode::SMSG_MESSAGECHAT), 3u);

    send_chat(b, ChatMsgType::CHAT_MSG_SAY, "Hay alguien");  // ghosts do hear the living
    tw.tick();
    TF_CHECK_EQ(a.count(Opcode::SMSG_MESSAGECHAT), 4u);
}
