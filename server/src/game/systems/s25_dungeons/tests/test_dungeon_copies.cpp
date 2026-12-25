// Who goes into a copy, who comes out and when it closes
// (docs/sistemas/25-mazmorras.md), with the whole server installed.
#include "common/metrics.hpp"
#include "game/core/contracts/s12_loot.hpp"
#include "game/core/contracts/s24_persistence.hpp"
#include "game/systems/s25_dungeons/tests/dungeon_fixture.hpp"

#include <algorithm>
#include <cmath>

using namespace tf;
using namespace tf::s25;
using namespace tf::s25::test;
using std::chrono::milliseconds;
using std::chrono::minutes;
using std::chrono::seconds;

namespace {

constexpr std::uint32_t kBandit = 4, kGiant = 10;

bool sees(DungeonWorld& w, const Hero& who, ObjectGuid what) {
    return w.service<IVisibility>().can_see(w.player(who), what);
}

}  // namespace

TF_TEST(dungeon_is_offered_at_the_entrance_and_withdrawn_away_from_it) {
    DungeonWorld w;
    auto hero = w.hero();
    auto offer = hero.client.expect(Opcode::SMSG_DUNGEON_OFFER);
    TF_CHECK(offer.has_value());
    if (!offer) return;
    TF_CHECK_EQ(offer->payload.read_u32().value_or(0), kDungeon);
    TF_CHECK_EQ(offer->payload.read_string().value_or(""), std::string("Bodega de prueba"));
    offer->payload.read_string();
    TF_CHECK_EQ(static_cast<int>(offer->payload.read_u8().value_or(0)), 10);
    TF_CHECK_EQ(static_cast<int>(offer->payload.read_u8().value_or(0)), 14);
    TF_CHECK_EQ(static_cast<int>(offer->payload.read_u8().value_or(9)), 0);
    TF_CHECK_EQ(static_cast<int>(offer->payload.read_u8().value_or(9)), 0);
    TF_CHECK_EQ(static_cast<int>(offer->payload.read_u8().value_or(0)), 2);
    TF_CHECK_EQ(offer->payload.remaining(), 0u);

    w.tw.advance(seconds(2));
    TF_CHECK_EQ(hero.client.count(Opcode::SMSG_DUNGEON_OFFER), std::size_t(0));  // once, not every tick

    w.put(hero, w.entrance().x + 6.0f, w.entrance().y);
    w.tw.advance(milliseconds(500));
    auto gone = hero.client.expect(Opcode::SMSG_DUNGEON_OFFER);
    TF_CHECK(gone && gone->payload.read_u32().value_or(9) == 0);
}

// Cut in combat and back in the same body (02, R43): the new client has not seen it.
TF_TEST(dungeon_is_offered_again_to_who_comes_back_to_its_body) {
    DungeonWorld w;
    auto hero = w.hero();
    hero.client.take_received();
    w.tw.world().events().publish(PlayerEnteredWorld{w.player(hero).guid(), false, true});
    w.tw.advance(seconds(1));
    TF_CHECK_EQ(hero.client.count(Opcode::SMSG_DUNGEON_OFFER), std::size_t(1));
}

TF_TEST(dungeon_entrance_of_the_other_faction_is_not_offered) {
    DungeonWorld w;
    auto hero = w.hero(Faction::veil);
    TF_CHECK_EQ(hero.client.count(Opcode::SMSG_DUNGEON_OFFER), std::size_t(1));
    hero.client.take_received();
    w.service<IVisibility>().relocate(w.player(hero), w.entrance(Faction::seal));
    w.tw.advance(milliseconds(500));
    auto offer = hero.client.expect(Opcode::SMSG_DUNGEON_OFFER);
    TF_CHECK(offer && offer->payload.read_u32().value_or(9) == 0);
    TF_CHECK(w.enter(hero) == DungeonResult::DUNGEON_TOO_FAR);
}

TF_TEST(dungeon_enter_is_refused_with_its_reason) {
    DungeonWorld w;
    auto low = w.hero(Faction::seal, 9);
    TF_CHECK(w.enter(low) == DungeonResult::DUNGEON_LEVEL_TOO_LOW);
    TF_CHECK(w.enter(low, 3) == DungeonResult::DUNGEON_NOT_AVAILABLE);

    auto hero = w.hero();
    w.put(hero, w.entrance().x + 6.0f, w.entrance().y);
    TF_CHECK(w.enter(hero) == DungeonResult::DUNGEON_TOO_FAR);
    w.put(hero, w.entrance().x, w.entrance().y);

    Creature* bandit = w.service<ICreatures>().spawn(kBandit, w.entrance());
    w.service<ICombat>().deal_damage(w.player(hero), *bandit, 1, DamageSchool::holy, 0, false, true);
    TF_CHECK(w.enter(hero) == DungeonResult::DUNGEON_IN_COMBAT);
    w.service<ICombat>().deal_damage(*bandit, w.player(hero), 1'000'000, DamageSchool::holy, 0, false, true);
    w.tw.tick();
    TF_CHECK(w.service<IDeath>().is_dead(w.player(hero)));
    TF_CHECK(w.enter(hero) == DungeonResult::DUNGEON_DEAD);
    TF_CHECK_EQ(w.map_of(hero), 0u);
    TF_CHECK_EQ(w.creatures_on(kFirstMap), std::size_t(0));  // nothing was opened
}

TF_TEST(dungeon_enter_opens_a_copy_with_its_creatures_and_leave_returns_to_the_entrance) {
    DungeonWorld w;
    auto hero = w.hero();
    const auto before = w.player(hero).position;
    TF_CHECK(w.enter(hero) == DungeonResult::DUNGEON_OK);
    TF_CHECK_EQ(w.map_of(hero), kFirstMap);
    TF_CHECK_EQ(w.service<IDungeons>().dungeon_of_map(kFirstMap), kDungeon);
    TF_CHECK_EQ(w.creatures_on(kFirstMap), std::size_t(4));
    TF_CHECK_EQ(static_cast<int>(w.creature(kBandit, kFirstMap)->level), 10);

    w.tw.tick();
    const auto state = w.state(hero);
    TF_CHECK(state.has_value());
    if (state) {
        TF_CHECK_EQ(state->dungeon_id, kDungeon);
        TF_CHECK_EQ(state->group_size, 1);
        TF_CHECK_EQ(state->killed.size(), std::size_t(2));
    }

    TF_CHECK(w.leave(hero) == DungeonResult::DUNGEON_OK);
    TF_CHECK_EQ(w.map_of(hero), before.map_id);
    TF_CHECK(std::hypot(w.player(hero).position.x - before.x, w.player(hero).position.y - before.y) < 0.1f);
    w.tw.tick();
    const auto out = w.state(hero);
    TF_CHECK(out && out->dungeon_id == 0);
    TF_CHECK(w.leave(hero) == DungeonResult::DUNGEON_NOT_AVAILABLE);  // not in one

    // Back to the same copy, not to another.
    TF_CHECK(w.enter(hero) == DungeonResult::DUNGEON_OK);
    TF_CHECK_EQ(w.map_of(hero), kFirstMap);
}

TF_TEST(dungeon_leave_is_refused_in_combat) {
    DungeonWorld w;
    auto hero = w.hero();
    w.enter(hero);
    w.service<ICombat>().deal_damage(w.player(hero), *w.creature(kBandit, kFirstMap), 1, DamageSchool::holy, 0, false, true);
    TF_CHECK(w.leave(hero) == DungeonResult::DUNGEON_IN_COMBAT);
    TF_CHECK_EQ(w.map_of(hero), kFirstMap);
}

TF_TEST(dungeon_group_shares_a_copy_and_two_groups_do_not_affect_each_other) {
    DungeonWorld w;
    auto a1 = w.hero();
    auto a2 = w.hero();
    auto b1 = w.hero();
    auto b2 = w.hero();
    w.group(a1, a2);
    w.group(b1, b2);
    for (auto* hero : {&a1, &a2, &b1, &b2}) TF_CHECK(w.enter(*hero) == DungeonResult::DUNGEON_OK);
    TF_CHECK_EQ(w.map_of(a1), w.map_of(a2));
    TF_CHECK_EQ(w.map_of(b1), w.map_of(b2));
    TF_CHECK(w.map_of(a1) != w.map_of(b1));

    // On the very same spot, only the partner is seen and heard.
    TF_CHECK(sees(w, a1, a2.guid));
    TF_CHECK(!sees(w, a1, b1.guid));
    TF_CHECK(!sees(w, a1, w.creature(kGiant, w.map_of(b1))->guid()));
    a2.client.take_received();
    b1.client.take_received();
    a1.client.send(Opcode::CMSG_MESSAGECHAT, [&](ByteBuffer& b) {
        b.write_u8(static_cast<std::uint8_t>(ChatMsgType::CHAT_MSG_SAY));
        b.write_string("");
        b.write_u32(0);
        b.write_string("hola");
    });
    w.tw.advance(milliseconds(200));
    TF_CHECK_EQ(a2.client.count(Opcode::SMSG_MESSAGECHAT), std::size_t(1));
    TF_CHECK_EQ(b1.client.count(Opcode::SMSG_MESSAGECHAT), std::size_t(0));

    // A boss dies in one: nothing happens in the other, and neither its enemies wake up.
    w.kill(a1, kGiant);
    w.tw.tick();
    TF_CHECK(w.creature(kGiant, w.map_of(a1)) == nullptr);
    TF_CHECK(w.creature(kGiant, w.map_of(b1)) != nullptr);
    const auto state = w.state(a2);
    TF_CHECK(state && state->killed.at(0) && !state->killed.at(1));
    TF_CHECK(w.service<ITerrain>().is_walkable(w.map_of(a1), 38.5f, 6.5f));   // its vault opened
    TF_CHECK(!w.service<ITerrain>().is_walkable(w.map_of(b1), 38.5f, 6.5f));  // this one did not
    w.service<ICombat>().deal_damage(w.player(a1), *w.creature(kBandit, w.map_of(a1)), 1, DamageSchool::holy, 0, false, true);
    w.tw.tick();
    TF_CHECK(!w.service<ICombat>().in_combat(*w.creature(kBandit, w.map_of(b1))));
}

TF_TEST(dungeon_is_full_with_five) {
    DungeonWorld w;
    std::vector<Hero> heroes;
    for (int i = 0; i < 6; ++i) heroes.push_back(w.hero());
    for (int i = 1; i < 5; ++i) w.group(heroes[0], heroes[static_cast<std::size_t>(i)]);
    for (int i = 0; i < 5; ++i) TF_CHECK(w.enter(heroes[static_cast<std::size_t>(i)]) == DungeonResult::DUNGEON_OK);
    // One leaves the group and, in its minute of grace, another takes its place.
    heroes[4].client.send(Opcode::CMSG_GROUP_LEAVE);
    w.tw.tick();
    w.group(heroes[0], heroes[5]);
    TF_CHECK(w.enter(heroes[5]) == DungeonResult::DUNGEON_FULL);
}

TF_TEST(dungeon_whoever_leaves_the_group_is_taken_out_after_a_minute) {
    DungeonWorld w;
    auto leader = w.hero();
    auto other = w.hero();
    auto third = w.hero();
    w.group(leader, other);
    w.group(leader, third);
    w.enter(leader);
    w.enter(other);
    other.client.send(Opcode::CMSG_GROUP_LEAVE);
    w.tw.advance(seconds(50));
    TF_CHECK_EQ(w.map_of(other), kFirstMap);
    const auto notices = w.notices(other);
    const auto warnings = std::count_if(notices.begin(), notices.end(), [](const std::string& n) { return n.find("60 segundos") != std::string::npos; });
    TF_CHECK_EQ(warnings, 1);  // once, and in time
    w.tw.advance(seconds(11));
    TF_CHECK_EQ(w.map_of(other), 0u);
    TF_CHECK_EQ(w.map_of(leader), kFirstMap);
}

TF_TEST(dungeon_copy_follows_whoever_forms_a_group_and_stays_when_it_breaks_up) {
    DungeonWorld w;
    auto hero = w.hero();
    auto friend_ = w.hero();
    w.enter(hero);
    w.group(hero, friend_);
    TF_CHECK(w.enter(friend_) == DungeonResult::DUNGEON_OK);
    TF_CHECK_EQ(w.map_of(friend_), kFirstMap);
    friend_.client.send(Opcode::CMSG_GROUP_LEAVE);  // a group of one is not a group
    w.tw.advance(seconds(62));
    TF_CHECK_EQ(w.map_of(hero), kFirstMap);
    TF_CHECK_EQ(w.map_of(friend_), 0u);
}

TF_TEST(dungeon_closes_after_half_an_hour_empty_and_its_map_is_used_again) {
    DungeonWorld w;
    auto hero = w.hero();
    w.enter(hero);
    w.kill(hero, kGiant);
    w.tw.advance(seconds(10));
    TF_CHECK(w.leave(hero) == DungeonResult::DUNGEON_OK);
    TF_CHECK_EQ(metrics().counter("dungeon.open_copies"), std::uint64_t(1));
    w.wait(hero, minutes(29));
    TF_CHECK(w.service<ITerrain>().static_map(kFirstMap) != nullptr);
    w.wait(hero, minutes(2));
    TF_CHECK(w.service<ITerrain>().static_map(kFirstMap) == nullptr);
    TF_CHECK_EQ(w.creatures_on(kFirstMap), std::size_t(0));
    TF_CHECK_EQ(metrics().counter("dungeon.open_copies"), std::uint64_t(0));

    TF_CHECK(w.enter(hero) == DungeonResult::DUNGEON_OK);
    TF_CHECK_EQ(w.map_of(hero), kFirstMap);
    TF_CHECK(w.creature(kGiant, kFirstMap) != nullptr);                     // everything alive again
    TF_CHECK(!w.service<ITerrain>().is_walkable(kFirstMap, 38.5f, 6.5f));  // and closed
}

TF_TEST(dungeon_reset_only_by_the_leader_with_nobody_inside) {
    DungeonWorld w;
    auto leader = w.hero();
    auto other = w.hero();
    w.group(leader, other);
    TF_CHECK(w.reset(leader) == DungeonResult::DUNGEON_NOT_AVAILABLE);  // no copy
    w.enter(leader);
    TF_CHECK(w.reset(leader) == DungeonResult::DUNGEON_NOT_AVAILABLE);  // somebody inside
    w.leave(leader);
    TF_CHECK(w.reset(other) == DungeonResult::DUNGEON_NOT_AVAILABLE);  // not the leader
    TF_CHECK(w.reset(leader) == DungeonResult::DUNGEON_OK);
    TF_CHECK(w.service<ITerrain>().static_map(kFirstMap) == nullptr);
}

TF_TEST(dungeon_no_more_than_five_new_copies_in_an_hour) {
    DungeonWorld w;
    auto hero = w.hero();
    for (int i = 0; i < 5; ++i) {
        TF_CHECK(w.enter(hero) == DungeonResult::DUNGEON_OK);
        TF_CHECK(w.leave(hero) == DungeonResult::DUNGEON_OK);
        if (i < 4) TF_CHECK(w.reset(hero) == DungeonResult::DUNGEON_OK);
    }
    TF_CHECK(w.enter(hero) == DungeonResult::DUNGEON_OK);  // the fifth again: not a new one
    w.leave(hero);
    w.reset(hero);
    TF_CHECK(w.enter(hero) == DungeonResult::DUNGEON_TOO_MANY);
}

TF_TEST(dungeon_with_every_copy_taken_the_first_one_waiting_goes_first) {
    DungeonWorld w("Dungeons.MaxCopies = 1\n");
    auto inside = w.hero();
    auto first = w.hero();
    auto second = w.hero();
    w.enter(inside);
    TF_CHECK(w.enter(first) == DungeonResult::DUNGEON_NOT_AVAILABLE);
    TF_CHECK(w.notices(first).back().find("cola: 1.") != std::string::npos);
    TF_CHECK(w.enter(second) == DungeonResult::DUNGEON_NOT_AVAILABLE);
    TF_CHECK(w.notices(second).back().find("cola: 2.") != std::string::npos);
    w.leave(inside);
    w.reset(inside);
    first.client.take_received();
    second.client.take_received();
    w.tw.advance(milliseconds(1500));
    TF_CHECK_EQ(first.client.count(Opcode::SMSG_DUNGEON_OFFER), std::size_t(1));  // its turn
    TF_CHECK_EQ(second.client.count(Opcode::SMSG_DUNGEON_OFFER), std::size_t(0));
    TF_CHECK_EQ(w.notices(first).size(), std::size_t(1));
    TF_CHECK(w.notices(second).empty());
    TF_CHECK(w.enter(second) == DungeonResult::DUNGEON_NOT_AVAILABLE);
    TF_CHECK(w.enter(first) == DungeonResult::DUNGEON_OK);
}

TF_TEST(dungeon_disconnected_inside_comes_back_to_its_copy) {
    DungeonWorld w;
    auto hero = w.hero();
    const auto account = w.player(hero).account_id;
    w.enter(hero);
    w.put(hero, 10.5f, 6.5f);
    w.disconnect(hero);
    TF_CHECK(w.world().find_player(hero.guid) == nullptr);
    TF_CHECK(w.reconnect(hero, account));
    if (!w.world().find_player(hero.guid)) return;
    TF_CHECK_EQ(w.map_of(hero), kFirstMap);
    w.tw.tick();
    const auto state = w.state(hero);
    TF_CHECK(state && state->dungeon_id == kDungeon);
    TF_CHECK(w.leave(hero) == DungeonResult::DUNGEON_OK);
    TF_CHECK(std::hypot(w.player(hero).position.x - w.entrance().x, w.player(hero).position.y - w.entrance().y) < 0.1f);
}

TF_TEST(dungeon_disconnected_inside_appears_at_the_entrance_if_its_copy_closed) {
    DungeonWorld w("Dungeons.EmptyMinutes = 1\n");
    auto hero = w.hero();
    auto other = w.hero();
    const auto account = w.player(hero).account_id;
    w.enter(hero);
    w.disconnect(hero);
    w.wait(other, minutes(2));
    TF_CHECK(w.service<ITerrain>().static_map(kFirstMap) == nullptr);
    // Another player's copy has its map now: it is not theirs.
    TF_CHECK(w.enter(other) == DungeonResult::DUNGEON_OK);
    TF_CHECK_EQ(w.map_of(other), kFirstMap);
    TF_CHECK(w.reconnect(hero, account));
    if (!w.world().find_player(hero.guid)) return;
    TF_CHECK_EQ(w.map_of(hero), 0u);
    TF_CHECK(std::hypot(w.player(hero).position.x - w.entrance().x, w.player(hero).position.y - w.entrance().y) < 0.1f);
}

// After a restart there are no copies: what is in the database is all there is.
TF_TEST(dungeon_character_saved_inside_a_copy_starts_outside_after_a_restart) {
    DungeonWorld w;
    auto hero = w.hero();
    const auto account = w.player(hero).account_id;
    w.disconnect(hero);
    const auto id = std::to_string(hero.guid.counter());
    auto& db = w.tw.characters_db();
    db.exec("UPDATE characters SET map_id = 64000, position_x = 5.5, position_y = 5.5 WHERE guid = " + id);
    db.exec("INSERT INTO character_dungeon VALUES (" + id + ", 123, 64, 0, " + std::to_string(w.entrance().x) + ", " +
            std::to_string(w.entrance().y) + ")");
    TF_CHECK(w.reconnect(hero, account));
    if (!w.world().find_player(hero.guid)) return;
    TF_CHECK_EQ(w.map_of(hero), 0u);
    TF_CHECK(std::hypot(w.player(hero).position.x - w.entrance().x, w.player(hero).position.y - w.entrance().y) < 0.1f);
    w.disconnect(hero);

    // Without that row, as a last resort, where its race starts.
    db.exec("DELETE FROM character_dungeon WHERE guid = " + id);
    db.exec("UPDATE characters SET map_id = 64000, position_x = 5.5, position_y = 5.5 WHERE guid = " + id);
    TF_CHECK(w.reconnect(hero, account));
    if (!w.world().find_player(hero.guid)) return;
    TF_CHECK_EQ(w.map_of(hero), 0u);
    TF_CHECK(w.service<ITerrain>().is_walkable(0, w.player(hero).position.x, w.player(hero).position.y));
}

// Nobody makes a copy their home: it closes.
TF_TEST(dungeon_innkeeper_inside_a_copy_does_not_bind_the_hearthstone) {
    constexpr std::uint32_t kInnkeeper = 103;
    DungeonWorld w;
    auto hero = w.hero();
    const auto bind = [&] {
        Creature* npc = w.service<ICreatures>().spawn(kInnkeeper, w.player(hero).position);
        TF_CHECK(npc && w.service<ICreatures>().has_npc_flag(*npc, NpcFlag::innkeeper));
        hero.client.take_received();
        if (npc) hero.client.send(Opcode::CMSG_BINDER_ACTIVATE, [&](ByteBuffer& b) { b.write_u64(npc->guid().raw); });
        w.tw.tick();
        return hero.client.count(Opcode::SMSG_BIND_POINT);
    };
    TF_CHECK_EQ(bind(), std::size_t(1));  // outside it does
    TF_CHECK(w.enter(hero) == DungeonResult::DUNGEON_OK);
    TF_CHECK_EQ(bind(), std::size_t(0));
}

// Two copies of the same dungeon for one player: theirs from before, and the
// one of a group that broke up with them inside. The last one is the good one.
TF_TEST(dungeon_with_two_copies_the_last_one_opened_is_used) {
    DungeonWorld w;
    auto hero = w.hero();
    auto mate = w.hero();
    w.enter(hero);
    const auto old_map = w.map_of(hero);
    w.leave(hero);
    w.enter(mate);
    const auto new_map = w.map_of(mate);
    TF_CHECK(old_map < new_map);
    w.group(mate, hero);
    TF_CHECK(w.enter(hero) == DungeonResult::DUNGEON_OK);
    TF_CHECK_EQ(w.map_of(hero), new_map);
    w.leave(mate);
    mate.client.send(Opcode::CMSG_GROUP_LEAVE);
    w.tw.tick();
    w.leave(hero);
    TF_CHECK(w.enter(hero) == DungeonResult::DUNGEON_OK);
    TF_CHECK_EQ(w.map_of(hero), new_map);
    // And it is the one that a new group takes.
    w.leave(hero);
    w.group(hero, mate);
    TF_CHECK(w.enter(mate) == DungeonResult::DUNGEON_OK);
    TF_CHECK_EQ(w.map_of(mate), new_map);
}
