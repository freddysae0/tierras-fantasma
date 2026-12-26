// Opcodes of system 20: announcements (R6), batched criteria, achievement
// lists, titles (R10-R14), privacy (R20) and statistics.
#include "game/core/contracts/s07_death.hpp"
#include "game/systems/s20_progression/tests/s20_fixture.hpp"
#include "tests/tf_test.hpp"

#include <algorithm>

using namespace tf;
using namespace tf::s20;
using namespace tf::s20::test;

TF_TEST(s20_messages_announced_achievement_reaches_nearby_and_guild_only) {
    Fixture f;
    auto aldara = f.add("Aldara", Faction::seal, 0.0f);
    auto near = f.add("Cerca", Faction::seal, 10.0f);
    auto guildmate = f.add("Hermana", Faction::seal, 500.0f);
    auto stranger = f.add("Lejos", Faction::seal, 500.0f);
    f.social->guilds[aldara.player->guid().raw] = 7;
    f.social->guilds[guildmate.player->guid().raw] = 7;

    f.regions(*aldara.player, 10);  // "Pies inquietos": not announced
    TF_CHECK_EQ(aldara.client.count(Opcode::SMSG_ACHIEVEMENT_EARNED), 1u);
    TF_CHECK_EQ(near.client.count(Opcode::SMSG_ACHIEVEMENT_EARNED), 0u);

    f.regions(*aldara.player, 40, 11);  // "Trazamapas": announced
    TF_CHECK_EQ(near.client.count(Opcode::SMSG_ACHIEVEMENT_EARNED), 1u);
    TF_CHECK_EQ(guildmate.client.count(Opcode::SMSG_ACHIEVEMENT_EARNED), 1u);
    TF_CHECK_EQ(stranger.client.count(Opcode::SMSG_ACHIEVEMENT_EARNED), 0u);
    auto packet = near.client.expect(Opcode::SMSG_ACHIEVEMENT_EARNED);
    if (packet) {
        auto b = reader(*packet);
        TF_CHECK_EQ(b.read_u64().value_or(0), aldara.player->guid().raw);
        TF_CHECK_EQ(b.read_string().value_or(""), std::string("Aldara"));
        TF_CHECK_EQ(b.read_u32().value_or(0), 7u);
    }
}

namespace {

class FakeDeath final : public IDeath {
public:
    std::vector<std::uint64_t> ghosts;
    void kill_player(Player&, ObjectGuid) override {}
    bool is_ghost(const Player& p) const override { return std::ranges::find(ghosts, p.guid().raw) != ghosts.end(); }
    void resurrect(Player&, float) override {}
};

}  // namespace

// 07, R6: the living do not know that there is a ghost beside them.
TF_TEST(s20_messages_the_achievement_of_a_ghost_is_not_announced_to_the_living) {
    Fixture f;
    auto death = std::make_shared<FakeDeath>();
    f.tw.world().services().provide<IDeath>(death);
    auto ghost = f.add("Aldara", Faction::seal, 0.0f);
    auto living = f.add("Cerca", Faction::seal, 10.0f);
    auto other_ghost = f.add("Duna", Faction::seal, 12.0f);
    auto guildmate = f.add("Hermana", Faction::seal, 14.0f);
    f.social->guilds[ghost.player->guid().raw] = 7;
    f.social->guilds[guildmate.player->guid().raw] = 7;
    death->ghosts = {ghost.player->guid().raw, other_ghost.player->guid().raw};

    f.regions(*ghost.player, 50);  // up to "Trazamapas", the announced one
    TF_CHECK_EQ(living.client.count(Opcode::SMSG_ACHIEVEMENT_EARNED), 0u);
    TF_CHECK_EQ(other_ghost.client.count(Opcode::SMSG_ACHIEVEMENT_EARNED), 1u);
    TF_CHECK_EQ(guildmate.client.count(Opcode::SMSG_ACHIEVEMENT_EARNED), 1u);
}

TF_TEST(s20_messages_criteria_updates_are_batched_once_per_second) {
    Fixture f;
    auto bran = f.add("Bran");
    auto kill = [&] {
        f.tw.world().events().publish(
            CreatureKilled{ObjectGuid::make(GuidType::creature, 1), 3, 1, bran.player->guid(), bran.player->guid()});
    };
    kill();
    kill();
    f.tw.tick();
    TF_CHECK_EQ(bran.client.count(Opcode::SMSG_CRITERIA_UPDATE), 1u);
    auto packet = bran.client.expect(Opcode::SMSG_CRITERIA_UPDATE);
    if (packet) {
        auto b = reader(*packet);
        TF_CHECK_EQ(b.read_u8().value_or(0), std::uint8_t{3});  // 401, 501, 2201
        TF_CHECK_EQ(b.read_u32().value_or(0), 401u);
        TF_CHECK_EQ(b.read_u32().value_or(0), 2u);
    }
    kill();
    f.tw.tick();
    TF_CHECK_EQ(bran.client.count(Opcode::SMSG_CRITERIA_UPDATE), 0u);
    f.tw.advance(std::chrono::milliseconds(1000));
    TF_CHECK_EQ(bran.client.count(Opcode::SMSG_CRITERIA_UPDATE), 1u);
}

TF_TEST(s20_messages_achievement_list_of_others_only_when_near_or_grouped) {
    Fixture f;
    auto me = f.add("Yo", Faction::seal, 0.0f);
    auto near = f.add("Cerca", Faction::seal, 5.0f);
    auto far = f.add("Lejos", Faction::seal, 300.0f);
    f.regions(*near.player, 10);
    f.regions(*far.player, 10);
    auto query = [&](const Player& target) {
        me.client.send(Opcode::CMSG_ACHIEVEMENT_LIST_QUERY, [&](ByteBuffer& b) { b.write_u64(target.guid().raw); });
        f.tw.tick();
        f.tw.advance(std::chrono::milliseconds(5000));  // past the rate limit
    };
    query(*near.player);
    auto list = me.client.expect(Opcode::SMSG_ALL_ACHIEVEMENTS);
    TF_CHECK(list.has_value());
    if (list) TF_CHECK_EQ(reader(*list).read_u64().value_or(0), near.player->guid().raw);
    TF_CHECK_EQ(me.client.count(Opcode::SMSG_CRITERIA_UPDATE), 0u);  // never someone else's progress

    query(*far.player);
    TF_CHECK_EQ(me.client.count(Opcode::SMSG_ALL_ACHIEVEMENTS), 0u);
    f.social->groups[me.player->guid().raw] = 4;
    f.social->groups[far.player->guid().raw] = 4;
    query(*far.player);
    TF_CHECK_EQ(me.client.count(Opcode::SMSG_ALL_ACHIEVEMENTS), 1u);

    // Rate limit: two queries in a row, one answer.
    me.client.take_received();
    me.client.send(Opcode::CMSG_ACHIEVEMENT_LIST_QUERY, [&](ByteBuffer& b) { b.write_u64(me.player->guid().raw); });
    me.client.send(Opcode::CMSG_ACHIEVEMENT_LIST_QUERY, [&](ByteBuffer& b) { b.write_u64(me.player->guid().raw); });
    f.tw.tick();
    TF_CHECK_EQ(me.client.count(Opcode::SMSG_ALL_ACHIEVEMENTS), 1u);
}

namespace {

TitleResult set_title(Fixture& f, Character& c, std::uint32_t title, std::uint8_t show = 1) {
    c.client.send(Opcode::CMSG_SET_TITLE, [&](ByteBuffer& b) {
        b.write_u32(title);
        b.write_u8(show);
    });
    f.tw.tick();
    auto reply = c.client.expect(Opcode::SMSG_SET_TITLE_RESULT);
    if (!reply) return static_cast<TitleResult>(0xFF);
    return static_cast<TitleResult>(reader(*reply).read_u8().value_or(0xFF));
}

}  // namespace

// Spec test 3: a title you own shows to the people around; one you do not, rejected.
TF_TEST(s20_title_only_an_owned_title_can_be_chosen_and_others_see_it) {
    Fixture f;
    auto aldara = f.add("Aldara", Faction::seal, 0.0f);
    auto near = f.add("Cerca", Faction::seal, 5.0f);
    TF_CHECK(set_title(f, aldara, 2) == TitleResult::TITLE_NOT_OWNED);
    TF_CHECK_EQ(f.progression->active_title(*aldara.player), 0u);

    f.tw.advance(std::chrono::milliseconds(5000));
    TF_CHECK(f.progression->grant_title(*aldara.player, 2, "test"));
    TF_CHECK(!f.progression->grant_title(*aldara.player, 2, "test"));    // already owned
    TF_CHECK(!f.progression->grant_title(*aldara.player, 999, "test"));  // unknown
    TF_CHECK(set_title(f, aldara, 2) == TitleResult::TITLE_OK);
    TF_CHECK_EQ(f.progression->active_title(*aldara.player), 2u);
    TF_CHECK(f.progression->show_title_in_chat(*aldara.player));
    auto changed = near.client.expect(Opcode::SMSG_TITLE_CHANGED);
    TF_CHECK(changed.has_value());
    if (changed) {
        auto b = reader(*changed);
        TF_CHECK_EQ(b.read_u64().value_or(0), aldara.player->guid().raw);
        TF_CHECK_EQ(b.read_u32().value_or(0), 2u);
    }
    TF_CHECK(set_title(f, aldara, 0) == TitleResult::TITLE_RATE_LIMITED);
    f.tw.advance(std::chrono::milliseconds(5000));
    TF_CHECK(set_title(f, aldara, 0) == TitleResult::TITLE_OK);
    TF_CHECK_EQ(f.progression->active_title(*aldara.player), 0u);
}

// R12: the title is not in SMSG_OBJECT_CREATE, so it is sent when somebody comes into view.
TF_TEST(s20_title_is_read_by_whoever_comes_near_later) {
    Fixture f;
    auto aldara = f.add("Aldara", Faction::seal, 0.0f);
    auto late = f.add("Tarde", Faction::seal, 500.0f);
    auto shown = [&] {
        late.client.take_received();
        f.tw.world().events().publish(EntityShown{late.player->guid(), aldara.player->guid()});
        return late.client.expect(Opcode::SMSG_TITLE_CHANGED);
    };
    TF_CHECK(!shown().has_value());  // nothing to say without a title
    TF_CHECK(f.progression->grant_title(*aldara.player, 2, "test"));
    TF_CHECK(set_title(f, aldara, 2) == TitleResult::TITLE_OK);
    auto told = shown();
    TF_CHECK(told.has_value());
    if (told) {
        auto b = reader(*told);
        TF_CHECK_EQ(b.read_u64().value_or(0), aldara.player->guid().raw);
        TF_CHECK_EQ(b.read_u32().value_or(0), 2u);
    }
}

TF_TEST(s20_title_gm_grants_and_revokes_with_a_reason) {
    Fixture f;
    auto commands = std::make_shared<FakeCommands>();
    f.tw.world().services().provide<ICommands>(commands);
    f.tw.tick();  // commands are registered on the first tick 19 exists
    TF_CHECK(commands->handlers.contains("title"));
    auto aldara = f.add("Aldara");
    CommandContext ctx;
    ctx.access_level = 2;
    ctx.args = {"grant", "Aldara", "4"};
    TF_CHECK_EQ(commands->handlers["title"](ctx), std::string("Título concedido."));
    TF_CHECK(f.progression->has_title(*aldara.player, 4));
    f.tw.advance(std::chrono::milliseconds(5000));
    TF_CHECK(set_title(f, aldara, 4) == TitleResult::TITLE_OK);
    f.save(*aldara.player);

    ctx.args = {"revoke", "Aldara", "4"};
    TF_CHECK_EQ(commands->handlers["title"](ctx), std::string("Retirar un título necesita un motivo."));
    ctx.args = {"revoke", "Aldara", "4", "concedido", "por", "error"};
    TF_CHECK_EQ(commands->handlers["title"](ctx), std::string("Título retirado."));
    TF_CHECK(!f.progression->has_title(*aldara.player, 4));
    TF_CHECK_EQ(f.progression->active_title(*aldara.player), 0u);
    TF_CHECK_EQ(aldara.client.count(Opcode::SMSG_TITLE_LOST), 1u);
    auto row = f.tw.characters_db().prepare("SELECT COUNT(*) FROM character_title WHERE title_id = 4");
    TF_CHECK(row.step());
    TF_CHECK_EQ(row.column_int(0), std::int64_t{0});
}

TF_TEST(s20_privacy_hiding_is_allowed_showing_outside_the_game_is_not_yet) {
    Fixture f;
    auto aldara = f.add("Aldara");
    aldara.client.send(Opcode::CMSG_SET_PRIVACY, [](ByteBuffer& b) {
        b.write_u8(0);  // asks to appear outside the game: refused (R20, protected accounts)
        b.write_u8(1);
    });
    f.tw.tick();
    auto reply = aldara.client.expect(Opcode::SMSG_PRIVACY);
    TF_CHECK(reply.has_value());
    if (reply) {
        auto b = reader(*reply);
        TF_CHECK_EQ(b.read_u8().value_or(9), std::uint8_t{1});
        TF_CHECK_EQ(b.read_u8().value_or(9), std::uint8_t{1});
    }
    TF_CHECK(f.state(*aldara.player).hide_ingame);
    TF_CHECK(f.state(*aldara.player).hide_public);
}

TF_TEST(s20_statistics_query_returns_every_statistic) {
    Fixture f;
    auto aldara = f.add("Aldara");
    f.regions(*aldara.player, 3);
    aldara.client.send(Opcode::CMSG_STATISTICS_QUERY);
    f.tw.tick();
    auto reply = aldara.client.expect(Opcode::SMSG_STATISTICS);
    TF_CHECK(reply.has_value());
    if (!reply) return;
    auto b = reader(*reply);
    TF_CHECK_EQ(b.read_u8().value_or(0), static_cast<std::uint8_t>(kStatCount));
    std::uint32_t regions = 0;
    for (std::size_t i = 0; i < kStatCount; ++i) {
        const auto stat = b.read_u8().value_or(0xFF);
        const auto value = b.read_u32().value_or(0);
        if (stat == static_cast<std::uint8_t>(StatisticId::STAT_REGIONS_DISCOVERED)) regions = value;
    }
    TF_CHECK_EQ(regions, 3u);
}

// Spec test 12: malformed packets are dropped without an answer.
TF_TEST(s20_messages_malformed_packets_are_dropped) {
    Fixture f;
    auto aldara = f.add("Aldara");
    aldara.client.send(Opcode::CMSG_SET_TITLE, [](ByteBuffer& b) { b.write_u8(1); });
    aldara.client.send(Opcode::CMSG_ACHIEVEMENT_LIST_QUERY);
    aldara.client.send(Opcode::CMSG_LEADERBOARD_QUERY, [](ByteBuffer& b) { b.write_u8(0); });
    aldara.client.send(Opcode::SMSG_ACHIEVEMENT_EARNED, [](ByteBuffer& b) { b.write_u32(7); });
    f.tw.tick();
    TF_CHECK(aldara.client.take_received().empty());
    TF_CHECK(f.state(*aldara.player).achievements.empty());
}
