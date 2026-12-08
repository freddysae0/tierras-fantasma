// Guilds (R29-R35, R38, R40), names, and the persistence of groups and guilds.
#include "common/metrics.hpp"
#include "game/systems/s15_social/names.hpp"
#include "game/systems/s15_social/tests/social_fixture.hpp"
#include "tests/tf_test.hpp"

using namespace tf;
using namespace tf::s15;
using namespace tf::s15::test;

namespace {

void create(SocialWorld& sw, Character& c, const std::string& name) { send_name(sw, c, Opcode::CMSG_GUILD_CREATE, name); }

// Founder with money, already in a guild called "Orden del Alba".
Character founder(SocialWorld& sw, const std::string& name = "Aldara") {
    auto c = sw.join(name);
    sw.money->wallet[c->guid()] = 5000;
    create(sw, c, "Orden del Alba");
    return c;
}

void join_guild(SocialWorld& sw, Character& inviter, Character& who) {
    send_name(sw, inviter, Opcode::CMSG_GUILD_INVITE, who->name);
    send(sw, who, Opcode::CMSG_GUILD_ACCEPT);
}

std::uint8_t rank_of(SocialWorld& sw, Character& c) {
    const Guild* guild = sw.social().find_guild(sw.social().guild_id(*c));
    return guild ? guild->members.at(c->guid()).rank : 0xFF;
}

void set_rank(SocialWorld& sw, Character& c, std::uint8_t rank) {
    // Shortcut for the tests: promote step by step from the master.
    const Guild* guild = sw.social().find_guild(sw.social().guild_id(*c));
    const_cast<Guild*>(guild)->members.at(c->guid()).rank = rank;
}

}  // namespace

TF_TEST(social_guild_names_follow_r29) {
    TF_CHECK(is_valid_guild_name("Orden del Alba"));
    TF_CHECK(is_valid_guild_name("Los Hijos d'Ávalon"));
    TF_CHECK(is_valid_guild_name("Peña"));
    TF_CHECK(!is_valid_guild_name("Ab"));
    TF_CHECK(!is_valid_guild_name("Orden  del Alba"));  // double space
    TF_CHECK(!is_valid_guild_name(" Orden"));
    TF_CHECK(!is_valid_guild_name("Orden 2"));
    TF_CHECK(!is_valid_guild_name(std::string(25, 'a')));
    TF_CHECK(is_valid_guild_name(std::string(24, 'a')));
    TF_CHECK_EQ(guild_name_key("Órden del ALBA"), guild_name_key("orden del alba"));
}

TF_TEST(social_guild_create_costs_money_and_needs_level_and_a_free_name) {
    SocialWorld sw;
    auto low = sw.join("Novata", Faction::seal, 0, 9);
    sw.money->wallet[low->guid()] = 5000;
    create(sw, low, "Orden del Alba");
    TF_CHECK(result(low) == SocialResult::SOCIAL_LEVEL_TOO_LOW);

    auto poor = sw.join("Pobre");
    sw.money->wallet[poor->guid()] = 999;
    create(sw, poor, "Orden del Alba");
    TF_CHECK(result(poor) == SocialResult::SOCIAL_NOT_ENOUGH_MONEY);
    TF_CHECK_EQ(sw.money->wallet[poor->guid()], 999u);

    auto a = sw.join("Aldara");
    sw.money->wallet[a->guid()] = 5000;
    create(sw, a, "Orden  del Alba");
    TF_CHECK(result(a) == SocialResult::SOCIAL_NAME_INVALID);
    create(sw, a, "Orden del Alba");
    TF_CHECK(result(a) == SocialResult::SOCIAL_OK);
    TF_CHECK_EQ(sw.money->wallet[a->guid()], 4000u);
    const auto id = sw.social().guild_id(*a);
    TF_CHECK(id != 0u);
    const Guild* guild = sw.social().find_guild(id);
    TF_CHECK(guild && guild->ranks.size() == 5 && guild->ranks[0].name == "Maestre");
    TF_CHECK(a.client.expect(Opcode::SMSG_GUILD_ROSTER).has_value());
    TF_CHECK_EQ(sw.social().guild_rights(*a), kAllGuildRights);
    create(sw, a, "Otra Orden");
    TF_CHECK(result(a) == SocialResult::SOCIAL_ALREADY_IN_GUILD);

    auto b = sw.join("Bran");
    sw.money->wallet[b->guid()] = 5000;
    create(sw, b, "ÓRDEN DEL ALBA");  // same key
    TF_CHECK(result(b) == SocialResult::SOCIAL_NAME_TAKEN);
}

TF_TEST(social_guild_create_without_money_system_is_refused) {
    SocialWorld sw("", false);
    auto a = sw.join("Aldara");
    create(sw, a, "Orden del Alba");
    TF_CHECK(result(a) == SocialResult::SOCIAL_NOT_AVAILABLE);
    TF_CHECK_EQ(sw.social().guild_count(), 0u);
}

TF_TEST(social_guild_invite_accept_same_faction_lowest_rank) {  // R32, R33
    SocialWorld sw;
    auto a = founder(sw);
    auto b = sw.join("Bran");
    sw.join("Velada", Faction::veil);

    send_name(sw, a, Opcode::CMSG_GUILD_INVITE, "Velada");
    TF_CHECK(result(a) == SocialResult::SOCIAL_NOT_AVAILABLE);
    send_name(sw, a, Opcode::CMSG_GUILD_INVITE, "Bran");
    TF_CHECK(result(a) == SocialResult::SOCIAL_OK);
    auto invite = b.client.expect(Opcode::SMSG_GUILD_INVITE);
    TF_CHECK(invite.has_value());
    send(sw, b, Opcode::CMSG_GUILD_ACCEPT);
    TF_CHECK(result(b) == SocialResult::SOCIAL_OK);
    TF_CHECK_EQ(sw.social().guild_id(*b), sw.social().guild_id(*a));
    TF_CHECK_EQ(rank_of(sw, b), 4);  // Aspirante
    TF_CHECK(a.client.expect(Opcode::SMSG_GUILD_EVENT).has_value());

    // The roster: 2 members, at most one request every 5 s (R40).
    send(sw, b, Opcode::CMSG_GUILD_ROSTER);
    TF_CHECK(result(b) == SocialResult::SOCIAL_THROTTLED);  // the accept already sent one
    sw.tw.advance(std::chrono::seconds(5));
    send(sw, b, Opcode::CMSG_GUILD_ROSTER);
    auto roster = b.client.expect(Opcode::SMSG_GUILD_ROSTER);
    TF_CHECK(roster.has_value());
    if (roster) {
        ByteBuffer r(std::span(roster->payload.data()));
        r.read_u32();
        TF_CHECK_EQ(r.read_string().value_or(""), std::string("Orden del Alba"));
        r.read_string();
        const auto ranks = r.read_u8().value_or(0);
        for (std::uint8_t i = 0; i < ranks; ++i) {
            r.read_u8();
            r.read_string();
            r.read_u32();
        }
        TF_CHECK_EQ(r.read_u8().value_or(0), 2);
    }
}

TF_TEST(social_guild_ranks_limit_what_each_one_can_do) {  // cases 8, 17, 18, R31
    SocialWorld sw;
    auto master = founder(sw);
    auto officer = sw.join("Oficiala");
    auto aspirant = sw.join("Aspirante");
    auto member = sw.join("Miembro");
    for (auto* c : {&officer, &aspirant, &member}) join_guild(sw, master, *c);
    set_rank(sw, officer, 1);
    set_rank(sw, member, 3);

    send_guid(sw, officer, Opcode::CMSG_GUILD_PROMOTE, aspirant->guid());  // 4 -> 3
    TF_CHECK(result(officer) == SocialResult::SOCIAL_OK);
    send_guid(sw, officer, Opcode::CMSG_GUILD_PROMOTE, aspirant->guid());  // 3 -> 2 (Veterano)
    TF_CHECK(result(officer) == SocialResult::SOCIAL_OK);
    TF_CHECK_EQ(rank_of(sw, aspirant), 2);
    send_guid(sw, officer, Opcode::CMSG_GUILD_PROMOTE, aspirant->guid());  // to Oficial: own rank
    TF_CHECK(result(officer) == SocialResult::SOCIAL_RANK_TOO_HIGH);
    TF_CHECK_EQ(rank_of(sw, aspirant), 2);

    // The officer lacks manage_ranks: cannot give itself more rights.
    send(sw, officer, Opcode::CMSG_GUILD_RANKS, [](ByteBuffer& w) {
        w.write_u8(static_cast<std::uint8_t>(GuildRankAction::GUILD_RANK_EDIT));
        w.write_u8(1);
        w.write_string("Oficial");
        w.write_u32(kAllGuildRights);
    });
    TF_CHECK(result(officer) == SocialResult::SOCIAL_NO_PERMISSION);

    // A modified client: a Miembro tries to remove someone.
    const auto before = metrics().counter("guild_actions_total.remove.no_permission");
    send_guid(sw, member, Opcode::CMSG_GUILD_REMOVE, aspirant->guid());
    TF_CHECK(result(member) == SocialResult::SOCIAL_NO_PERMISSION);
    TF_CHECK_EQ(metrics().counter("guild_actions_total.remove.no_permission"), before + 1);

    send_guid(sw, officer, Opcode::CMSG_GUILD_REMOVE, master->guid());
    TF_CHECK(result(officer) == SocialResult::SOCIAL_RANK_TOO_HIGH);
    send_guid(sw, officer, Opcode::CMSG_GUILD_REMOVE, member->guid());
    TF_CHECK(result(officer) == SocialResult::SOCIAL_OK);
    TF_CHECK_EQ(sw.social().guild_id(*member), 0u);

    // The master edits a lower rank; nobody edits its own or a higher one.
    send(sw, master, Opcode::CMSG_GUILD_RANKS, [](ByteBuffer& w) {
        w.write_u8(static_cast<std::uint8_t>(GuildRankAction::GUILD_RANK_EDIT));
        w.write_u8(2);
        w.write_string("Escudero");
        w.write_u32(static_cast<std::uint32_t>(GuildRight::chat_listen) | static_cast<std::uint32_t>(GuildRight::invite));
    });
    TF_CHECK(result(master) == SocialResult::SOCIAL_OK);
    TF_CHECK(sw.social().guild_rights(*aspirant) & static_cast<std::uint32_t>(GuildRight::invite));
    send(sw, master, Opcode::CMSG_GUILD_RANKS, [](ByteBuffer& w) {
        w.write_u8(static_cast<std::uint8_t>(GuildRankAction::GUILD_RANK_EDIT));
        w.write_u8(0);
        w.write_string("Rey");
        w.write_u32(kAllGuildRights);
    });
    TF_CHECK(result(master) == SocialResult::SOCIAL_RANK_TOO_HIGH);

    send_guid(sw, officer, Opcode::CMSG_GUILD_DEMOTE, aspirant->guid());
    TF_CHECK(result(officer) == SocialResult::SOCIAL_OK);
    TF_CHECK_EQ(rank_of(sw, aspirant), 3);
}

TF_TEST(social_guild_full_at_the_limit) {  // case 12, R30
    SocialWorld sw("Social.Guild.MaxMembers = 2\n");
    auto a = founder(sw);
    auto b = sw.join("Bran");
    sw.join("Cira");
    join_guild(sw, a, b);
    send_name(sw, a, Opcode::CMSG_GUILD_INVITE, "Cira");
    TF_CHECK(result(a) == SocialResult::SOCIAL_GUILD_FULL);
}

TF_TEST(social_guild_rejoin_waits_24_hours) {  // case 13, R34
    SocialWorld sw;
    std::int64_t now = 1'000'000;
    sw.social().set_clock_for_tests([&] { return now; });
    auto a = founder(sw);
    auto b = sw.join("Bran");
    join_guild(sw, a, b);
    send(sw, b, Opcode::CMSG_GUILD_LEAVE);
    TF_CHECK(result(b) == SocialResult::SOCIAL_OK);
    TF_CHECK_EQ(sw.social().guild_id(*b), 0u);

    now += 23 * 3600;
    join_guild(sw, a, b);
    TF_CHECK(result(b) == SocialResult::SOCIAL_COOLDOWN);
    now += 3600;
    join_guild(sw, a, b);
    TF_CHECK(result(b) == SocialResult::SOCIAL_OK);
}

TF_TEST(social_guild_motd_up_to_128_characters) {  // case 14, R38
    SocialWorld sw;
    auto a = founder(sw);
    send_name(sw, a, Opcode::CMSG_GUILD_MOTD, std::string(129, 'm'));
    TF_CHECK(result(a) == SocialResult::SOCIAL_INVALID);
    send_name(sw, a, Opcode::CMSG_GUILD_MOTD, std::string(128, 'm'));
    TF_CHECK(result(a) == SocialResult::SOCIAL_OK);
    TF_CHECK_EQ(sw.social().find_guild(sw.social().guild_id(*a))->motd.size(), 128u);
    TF_CHECK(a.client.expect(Opcode::SMSG_GUILD_EVENT).has_value());

    auto b = sw.join("Bran");
    join_guild(sw, a, b);
    send_name(sw, b, Opcode::CMSG_GUILD_MOTD, "hola");  // Aspirante: no set_motd
    TF_CHECK(result(b) == SocialResult::SOCIAL_NO_PERMISSION);
}

TF_TEST(social_guild_master_hands_over_before_leaving) {  // case 21, R34, R35
    SocialWorld sw;
    auto a = founder(sw);
    auto b = sw.join("Bran");
    join_guild(sw, a, b);
    send(sw, a, Opcode::CMSG_GUILD_LEAVE);
    TF_CHECK(result(a) == SocialResult::SOCIAL_IS_GUILD_MASTER);
    send_guid(sw, a, Opcode::CMSG_GUILD_SET_LEADER, b->guid());
    TF_CHECK(result(a) == SocialResult::SOCIAL_OK);
    TF_CHECK_EQ(rank_of(sw, b), 0);
    TF_CHECK_EQ(rank_of(sw, a), 1);
    send(sw, a, Opcode::CMSG_GUILD_LEAVE);
    TF_CHECK(result(a) == SocialResult::SOCIAL_OK);

    send(sw, b, Opcode::CMSG_GUILD_LEAVE);  // alone: the guild is disbanded
    TF_CHECK(result(b) == SocialResult::SOCIAL_OK);
    TF_CHECK_EQ(sw.social().guild_count(), 0u);
    TF_CHECK_EQ(sw.social().guild_id(*b), 0u);
}

TF_TEST(social_persist_groups_and_guilds_survive_a_restart) {  // S6, case 5, R19
    SocialWorld sw;
    auto a = founder(sw);
    auto b = sw.join("Bran");
    join_guild(sw, a, b);
    send_name(sw, a, Opcode::CMSG_GUILD_MOTD, "Reunión al alba");
    send_name(sw, a, Opcode::CMSG_GROUP_INVITE, "Bran");
    send(sw, b, Opcode::CMSG_GROUP_ACCEPT);
    const auto group_id = sw.social().group_id(*a);
    const auto guild_id = sw.social().guild_id(*a);

    // A fresh Social over the same database (what a restart loads).
    Social restarted(sw.tw.world(), SocialSettings{}, {});
    restarted.load(sw.tw.characters_db());
    const Group* group = restarted.find_group(group_id);
    TF_CHECK(group != nullptr);
    if (group) {
        TF_CHECK(group->leader == a->guid());
        TF_CHECK_EQ(group->members.size(), 2u);
        TF_CHECK_EQ(group->members[1].name, std::string("Bran"));
    }
    TF_CHECK_EQ(restarted.group_id(*b), group_id);
    const Guild* guild = restarted.find_guild(guild_id);
    TF_CHECK(guild != nullptr);
    if (guild) {
        TF_CHECK_EQ(guild->name, std::string("Orden del Alba"));
        TF_CHECK_EQ(guild->motd, std::string("Reunión al alba"));
        TF_CHECK_EQ(guild->ranks.size(), 5u);
        TF_CHECK_EQ(guild->members.size(), 2u);
        TF_CHECK(guild->leader == a->guid());
    }
    TF_CHECK_EQ(restarted.guild_rights(*b), static_cast<std::uint32_t>(GuildRight::chat_listen));

    // Disbanding removes the rows.
    send(sw, b, Opcode::CMSG_GROUP_LEAVE);
    Social again(sw.tw.world(), SocialSettings{}, {});
    again.load(sw.tw.characters_db());
    TF_CHECK_EQ(again.group_count(), 0u);
}
