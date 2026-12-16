// The living never see a ghost; ghosts see each other (07: decision 4, R6).
// The real 07 and 21 together.
#include "game/core/contracts/s21_visibility.hpp"
#include "game/core/game_events.hpp"
#include "game/systems/s07_death/tests/s07_fakes.hpp"
#include "game/systems/s21_movement/tests/movement_test_helpers.hpp"
#include "tests/tf_test.hpp"

using namespace tf;
using namespace tf::test::s07;
using tf::test::s21::enter;
using tf::test::s21::only;
using tf::test::s21::read_create;
using tf::test::s21::read_guid;

namespace {

// The neutral graveyard of the fixture is at (0, 40).
struct GhostWorld {
    test::TestWorld tw{{"s07_death", "s21_movement"}, "World.DataDir = " + fixture_data_dir() + "\n"};
    std::shared_ptr<FakeStats> stats = std::make_shared<FakeStats>();
    GhostWorld() { tw.world().services().provide<IUnitStats>(stats); }

    IDeath& death() { return *tw.world().services().get<IDeath>(); }
    bool sees(const Player& who, const Player& whom) {
        return tw.world().services().get<IVisibility>()->can_see(who, whom.guid());
    }
    void kill(Player& player) { death().kill_player(player, {}); }
    void release(test::FakeClient& client) {
        tw.advance(std::chrono::milliseconds(1100));  // past the repop rate limit
        client.send(Opcode::CMSG_REPOP_REQUEST);
        tw.tick();
    }
};

std::size_t count_guid(const std::vector<Packet>& packets, Opcode opcode, const Player& player) {
    std::size_t n = 0;
    for (const auto& p : only(packets, opcode)) n += read_guid(p) == player.guid().raw;
    return n;
}

}  // namespace

TF_TEST(ghost_visibility_the_living_stop_seeing_who_releases_the_spirit) {
    GhostWorld w;
    auto a = w.tw.connect();
    auto b = w.tw.connect();
    auto c = w.tw.connect();
    Player& dead = enter(w.tw, a, "Aldara", 0.0f, 10.0f);
    Player& beside = enter(w.tw, b, "Bran", 2.0f, 10.0f);
    Player& at_graveyard = enter(w.tw, c, "Ciro", 2.0f, 60.0f);
    w.kill(dead);
    w.tw.tick();
    TF_CHECK(w.sees(beside, dead));  // the body is seen until the spirit leaves
    TF_CHECK(!w.sees(at_graveyard, dead));
    b.take_received();
    c.take_received();

    w.release(a);
    TF_CHECK(w.death().is_ghost(dead));
    TF_CHECK(!w.sees(beside, dead));  // at once, not at the next batch
    const auto to_b = b.take_received();
    TF_CHECK_EQ(count_guid(to_b, Opcode::SMSG_OBJECT_DESTROY, dead), 1u);
    TF_CHECK_EQ(count_guid(to_b, Opcode::SMSG_MOVE_UPDATE, dead), 0u);  // nor where it went
    w.tw.advance(std::chrono::milliseconds(600));
    TF_CHECK_EQ(count_guid(c.take_received(), Opcode::SMSG_OBJECT_CREATE, dead), 0u);  // not even for a moment
    TF_CHECK(!w.sees(at_graveyard, dead));
    TF_CHECK(w.sees(dead, beside));  // the ghost does see the living
}

TF_TEST(ghost_visibility_ghosts_see_each_other_as_ghosts) {
    GhostWorld w;
    auto a = w.tw.connect();
    auto b = w.tw.connect();
    Player& one = enter(w.tw, a, "Aldara", 0.0f, 10.0f);
    Player& two = enter(w.tw, b, "Bran", 100.0f, 10.0f);
    w.kill(one);
    w.release(a);
    w.kill(two);
    a.take_received();
    b.take_received();
    w.release(b);
    TF_CHECK(w.sees(one, two));
    TF_CHECK(w.sees(two, one));
    for (auto* client : {&a, &b}) {
        bool found = false;
        for (const auto& p : only(client->take_received(), Opcode::SMSG_OBJECT_CREATE)) {
            const auto seen = read_create(p);
            if (seen.guid != (client == &a ? two : one).guid().raw) continue;
            found = true;
            TF_CHECK_EQ(int(seen.is_ghost), 1);  // or the client would draw a corpse
        }
        TF_CHECK(found);
    }
}

TF_TEST(ghost_visibility_coming_back_to_life_changes_sides) {
    GhostWorld w;
    auto a = w.tw.connect();
    auto b = w.tw.connect();
    auto c = w.tw.connect();
    Player& one = enter(w.tw, a, "Aldara", 0.0f, 30.0f);
    Player& other_ghost = enter(w.tw, b, "Bran", 5.0f, 30.0f);
    Player& living = enter(w.tw, c, "Ciro", 2.0f, 30.0f);
    w.kill(one);
    w.release(a);
    w.kill(other_ghost);
    w.release(b);
    TF_CHECK(w.sees(one, other_ghost));
    c.take_received();

    w.death().resurrect(one, 0.5f);
    TF_CHECK(w.sees(living, one));
    TF_CHECK(!w.sees(one, other_ghost));
    TF_CHECK(w.sees(other_ghost, one));
    const auto creates = only(c.take_received(), Opcode::SMSG_OBJECT_CREATE);
    TF_CHECK_EQ(creates.size(), 1u);
    if (creates.size() == 1) TF_CHECK_EQ(int(read_create(creates[0]).is_ghost), 0);
}

// By a spell, from the far graveyard to its body: whoever sees it appear there
// is never told that it has no health.
TF_TEST(ghost_visibility_who_comes_back_far_away_appears_alive) {
    GhostWorld w;
    auto a = w.tw.connect();
    auto b = w.tw.connect();
    Player& one = enter(w.tw, a, "Aldara", 0.0f, 140.0f);
    Player& living = enter(w.tw, b, "Bran", 2.0f, 140.0f);
    w.kill(one);
    w.release(a);
    TF_CHECK(!w.sees(living, one));
    TF_CHECK_EQ(w.death().corpse_position(one).value_or(Position{}).y, 140.0f);
    std::vector<std::uint32_t> shown_with;
    w.tw.world().events().subscribe<EntityShown>([&](const EntityShown& e) {
        if (e.viewer == living.guid() && e.entity == one.guid()) shown_with.push_back(w.stats->health(one));
    });
    w.death().resurrect(one, 0.5f);
    TF_CHECK_EQ(shown_with.size(), 1u);
    if (!shown_with.empty()) TF_CHECK_EQ(shown_with[0], 50u);
    TF_CHECK(!w.death().corpse_position(one).has_value());
}

TF_TEST(ghost_visibility_entering_as_a_living_next_to_a_ghost) {
    GhostWorld w;
    auto a = w.tw.connect();
    auto b = w.tw.connect();
    Player& ghost = enter(w.tw, a, "Aldara", 0.0f, 10.0f);
    w.kill(ghost);
    w.release(a);
    Player& late = enter(w.tw, b, "Bran", 1.0f, 40.0f);
    w.tw.advance(std::chrono::milliseconds(600));
    TF_CHECK(!w.sees(late, ghost));
    TF_CHECK_EQ(count_guid(b.take_received(), Opcode::SMSG_OBJECT_CREATE, ghost), 0u);
}
