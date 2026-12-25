// Groups of up to 5 (R12-R20) and GroupChanged.
#include "game/systems/s15_social/tests/social_fixture.hpp"
#include "tests/tf_test.hpp"

#include <vector>

using namespace tf;
using namespace tf::s15;
using namespace tf::s15::test;

namespace {

void invite(SocialWorld& sw, Character& from, const std::string& name) { send_name(sw, from, Opcode::CMSG_GROUP_INVITE, name); }

SocialResult invite_result(SocialWorld& sw, Character& from, const std::string& name) {
    invite(sw, from, name);
    return result(from);
}

void accept(SocialWorld& sw, Character& c) { send(sw, c, Opcode::CMSG_GROUP_ACCEPT); }

// Reads the member guids of the last SMSG_GROUP_LIST received.
std::vector<ObjectGuid> listed_members(Character& c, std::uint32_t* group_id = nullptr) {
    std::vector<ObjectGuid> out;
    std::optional<Packet> last;
    while (auto packet = c.client.expect(Opcode::SMSG_GROUP_LIST)) last = std::move(packet);
    if (!last) return out;
    ByteBuffer b(std::span(last->payload.data()));
    const auto id = b.read_u32().value_or(0);
    if (group_id) *group_id = id;
    b.read_u64();
    b.read_u8();
    b.read_u8();
    b.read_u64();
    const auto count = b.read_u8().value_or(0);
    for (std::uint8_t i = 0; i < count; ++i) {
        out.push_back(ObjectGuid{b.read_u64().value_or(0)});
        b.read_string();
        b.read_u8();
        b.read_u8();
        b.read_u8();
    }
    return out;
}

}  // namespace

TF_TEST(social_group_of_five_and_the_sixth_is_full) {  // case 3, R12
    SocialWorld sw;
    std::vector<std::uint32_t> changes;
    sw.tw.world().events().subscribe<GroupChanged>([&](const GroupChanged& e) { changes.push_back(e.group_id); });
    auto a = sw.join("Aldara");
    std::vector<Character> others;
    for (const char* name : {"Bran", "Cira", "Duna", "Enol", "Fael"}) others.push_back(sw.join(name));

    TF_CHECK(invite_result(sw, a, "Bran") == SocialResult::SOCIAL_OK);
    auto invite_packet = others[0].client.expect(Opcode::SMSG_GROUP_INVITE);
    TF_CHECK(invite_packet.has_value());
    TF_CHECK_EQ(sw.social().group_id(*a), 0u);  // no group until someone accepts
    accept(sw, others[0]);
    TF_CHECK(result(others[0]) == SocialResult::SOCIAL_OK);
    const auto id = sw.social().group_id(*a);
    TF_CHECK(id != 0u);
    TF_CHECK_EQ(sw.social().group_id(*others[0]), id);
    TF_CHECK(sw.social().group_leader(id) == a->guid());
    TF_CHECK_EQ(changes.size(), 1u);

    for (std::size_t i = 1; i < 4; ++i) {
        TF_CHECK(invite_result(sw, a, others[i]->name) == SocialResult::SOCIAL_OK);
        accept(sw, others[i]);
    }
    const auto members = sw.social().group_members(id);
    TF_CHECK_EQ(members.size(), 5u);
    if (members.size() == 5) {
        TF_CHECK(members[0] == a->guid());  // join order
        TF_CHECK(members[4] == others[3]->guid());
    }
    TF_CHECK_EQ(listed_members(others[3]).size(), 5u);
    TF_CHECK(invite_result(sw, a, "Fael") == SocialResult::SOCIAL_GROUP_FULL);
    TF_CHECK_EQ(changes.size(), 4u);

    // Only the leader invites (R13).
    TF_CHECK(invite_result(sw, others[0], "Fael") == SocialResult::SOCIAL_NOT_LEADER);
}

TF_TEST(social_group_leader_leaving_passes_to_the_oldest_and_two_disband) {  // case 4, R17, R18
    SocialWorld sw;
    std::vector<std::uint32_t> changes;
    sw.tw.world().events().subscribe<GroupChanged>([&](const GroupChanged& e) { changes.push_back(e.group_id); });
    auto a = sw.join("Aldara");
    auto b = sw.join("Bran");
    auto c = sw.join("Cira");
    invite(sw, a, "Bran");
    accept(sw, b);
    invite(sw, a, "Cira");
    accept(sw, c);
    const auto id = sw.social().group_id(*a);

    send(sw, a, Opcode::CMSG_GROUP_LEAVE);
    TF_CHECK(result(a) == SocialResult::SOCIAL_OK);
    TF_CHECK_EQ(sw.social().group_id(*a), 0u);
    TF_CHECK(sw.social().group_leader(id) == b->guid());  // joined before Cira
    std::uint32_t listed = 99;
    listed_members(a, &listed);
    TF_CHECK_EQ(listed, 0u);  // A is told it has no group

    changes.clear();
    send(sw, c, Opcode::CMSG_GROUP_LEAVE);
    TF_CHECK_EQ(sw.social().group_id(*b), 0u);
    TF_CHECK_EQ(sw.social().group_count(), 0u);
    TF_CHECK(sw.social().group_members(id).empty());
    TF_CHECK_EQ(changes.size(), 1u);
    TF_CHECK(changes.size() == 1 && changes[0] == id);
}

TF_TEST(social_group_invite_expires_after_60_seconds) {  // case 10, R14
    SocialWorld sw;
    auto a = sw.join("Aldara");
    auto b = sw.join("Bran");
    auto c = sw.join("Cira");
    invite(sw, a, "Bran");
    sw.tw.advance(std::chrono::seconds(59));
    accept(sw, b);
    TF_CHECK(result(b) == SocialResult::SOCIAL_OK);

    invite(sw, a, "Cira");
    sw.tw.advance(std::chrono::seconds(61));
    accept(sw, c);
    TF_CHECK(result(c) == SocialResult::SOCIAL_NO_INVITE);
    TF_CHECK_EQ(sw.social().group_id(*c), 0u);
}

TF_TEST(social_group_one_pending_invite_and_decline) {  // R14
    SocialWorld sw;
    auto a = sw.join("Aldara");
    auto b = sw.join("Bran");
    auto c = sw.join("Cira");
    invite(sw, a, "Cira");
    TF_CHECK(invite_result(sw, b, "Cira") == SocialResult::SOCIAL_INVITE_PENDING);
    a.client.take_received();
    send(sw, c, Opcode::CMSG_GROUP_DECLINE);
    TF_CHECK(result(c) == SocialResult::SOCIAL_OK);
    auto told = take_result(a);
    TF_CHECK(told && told->command == SocialCommand::SOCIAL_CMD_GROUP_DECLINE && told->name == "Cira");
    accept(sw, c);
    TF_CHECK(result(c) == SocialResult::SOCIAL_NO_INVITE);
}

TF_TEST(social_group_eleventh_invite_in_a_minute_is_throttled) {  // case 11, R15
    SocialWorld sw;
    auto a = sw.join("Aldara");
    for (int i = 0; i < 10; ++i) invite(sw, a, "Nadie");
    TF_CHECK(invite_result(sw, a, "Nadie") == SocialResult::SOCIAL_THROTTLED);
    sw.tw.advance(std::chrono::seconds(61));
    TF_CHECK(invite_result(sw, a, "Nadie") == SocialResult::SOCIAL_NOT_AVAILABLE);
}

TF_TEST(social_group_not_available_hides_why) {  // case 16, R10, R13
    SocialWorld sw;
    auto a = sw.join("Aldara");
    auto hater = sw.join("Bran");
    sw.join("Velada", Faction::veil);
    auto gone = sw.join("Cira");
    sw.leave(gone);
    send_name(sw, hater, Opcode::CMSG_ADD_IGNORE, "Aldara");

    TF_CHECK(invite_result(sw, a, "Bran") == SocialResult::SOCIAL_NOT_AVAILABLE);
    TF_CHECK(invite_result(sw, a, "Cira") == SocialResult::SOCIAL_NOT_AVAILABLE);
    TF_CHECK(invite_result(sw, a, "Velada") == SocialResult::SOCIAL_NOT_AVAILABLE);
    TF_CHECK(invite_result(sw, a, "Nadie") == SocialResult::SOCIAL_NOT_AVAILABLE);
    TF_CHECK(!hater.client.expect(Opcode::SMSG_GROUP_INVITE).has_value());
}

TF_TEST(social_group_last_place_goes_to_the_first_accept) {  // case 20
    SocialWorld sw;
    auto a = sw.join("Aldara");
    std::vector<Character> c;
    for (const char* name : {"Bran", "Cira", "Duna", "Enol", "Fael"}) c.push_back(sw.join(name));
    for (int i = 0; i < 3; ++i) {
        invite(sw, a, c[i]->name);
        accept(sw, c[i]);
    }
    invite(sw, a, "Enol");
    invite(sw, a, "Fael");
    c[3].client.take_received();
    c[4].client.take_received();
    c[3].client.send(Opcode::CMSG_GROUP_ACCEPT);
    c[4].client.send(Opcode::CMSG_GROUP_ACCEPT);
    sw.tw.tick();  // same tick
    const auto first = result(c[3]);
    const auto second = result(c[4]);
    const bool one_each = (first == SocialResult::SOCIAL_OK) != (second == SocialResult::SOCIAL_OK);
    TF_CHECK(one_each);
    TF_CHECK(first == SocialResult::SOCIAL_GROUP_FULL || second == SocialResult::SOCIAL_GROUP_FULL);
    TF_CHECK_EQ(sw.social().group_members(sw.social().group_id(*a)).size(), 5u);
}

TF_TEST(social_group_leader_kicks_sets_leader_and_loot) {  // R16, R20
    SocialWorld sw;
    auto a = sw.join("Aldara");
    auto b = sw.join("Bran");
    auto c = sw.join("Cira");
    invite(sw, a, "Bran");
    accept(sw, b);
    invite(sw, a, "Cira");
    accept(sw, c);
    const auto id = sw.social().group_id(*a);

    send_guid(sw, b, Opcode::CMSG_GROUP_UNINVITE, c->guid());
    TF_CHECK(result(b) == SocialResult::SOCIAL_NOT_LEADER);

    // Like in WoW, a new group rolls for what is uncommon or better.
    TF_CHECK_EQ(sw.social().group_loot_method(id), static_cast<std::uint8_t>(LootMethod::LOOT_NEED_GREED));
    TF_CHECK_EQ(sw.social().group_loot_threshold(id), 2);
    for (const int threshold : {1, 5}) {  // from uncommon to epic
        send(sw, a, Opcode::CMSG_GROUP_SET_LOOT, [&](ByteBuffer& w) {
            w.write_u8(static_cast<std::uint8_t>(LootMethod::LOOT_ROUND_ROBIN));
            w.write_u8(static_cast<std::uint8_t>(threshold));
            w.write_u64(0);
        });
        TF_CHECK(result(a) == SocialResult::SOCIAL_INVALID);
    }

    send(sw, a, Opcode::CMSG_GROUP_SET_LOOT, [&](ByteBuffer& w) {
        w.write_u8(static_cast<std::uint8_t>(LootMethod::LOOT_MASTER));
        w.write_u8(3);
        w.write_u64(b->guid().raw);
    });
    TF_CHECK(result(a) == SocialResult::SOCIAL_OK);
    TF_CHECK_EQ(sw.social().group_loot_method(id), static_cast<std::uint8_t>(LootMethod::LOOT_MASTER));
    TF_CHECK_EQ(sw.social().group_loot_threshold(id), 3);
    TF_CHECK(sw.social().group_master_looter(id) == b->guid());
    send(sw, a, Opcode::CMSG_GROUP_SET_LOOT, [&](ByteBuffer& w) {
        w.write_u8(9);  // unknown method
        w.write_u8(2);
        w.write_u64(0);
    });
    TF_CHECK(result(a) == SocialResult::SOCIAL_INVALID);

    send_guid(sw, a, Opcode::CMSG_GROUP_SET_LEADER, b->guid());
    TF_CHECK(result(a) == SocialResult::SOCIAL_OK);
    TF_CHECK(sw.social().group_leader(id) == b->guid());

    c.client.take_received();
    send_guid(sw, b, Opcode::CMSG_GROUP_UNINVITE, c->guid());
    TF_CHECK(result(b) == SocialResult::SOCIAL_OK);
    TF_CHECK_EQ(sw.social().group_id(*c), 0u);
    auto told = take_result(c);
    TF_CHECK(told && told->command == SocialCommand::SOCIAL_CMD_GROUP_UNINVITE);
    TF_CHECK_EQ(sw.social().group_members(id).size(), 2u);
}

TF_TEST(social_group_offline_leader_hands_over_after_5_minutes) {  // R17
    SocialWorld sw;
    auto a = sw.join("Aldara");
    auto b = sw.join("Bran");
    invite(sw, a, "Bran");
    accept(sw, b);
    const auto id = sw.social().group_id(*a);
    sw.leave(a);
    TF_CHECK_EQ(sw.social().group_members(id).size(), 2u);  // groups survive logouts (R19)
    sw.tw.advance(std::chrono::seconds(299), std::chrono::milliseconds(500));
    TF_CHECK(sw.social().group_leader(id) != b->guid());
    sw.tw.advance(std::chrono::seconds(2), std::chrono::milliseconds(500));
    TF_CHECK(sw.social().group_leader(id) == b->guid());
}
