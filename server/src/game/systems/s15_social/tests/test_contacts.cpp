// Friends and ignored (R1-R11) and the persistence of the lists (CharacterPart).
#include "game/systems/s15_social/tests/social_fixture.hpp"
#include "tests/tf_test.hpp"

using namespace tf;
using namespace tf::s15;
using namespace tf::s15::test;

TF_TEST(social_friend_status_only_with_mutual_friendship) {  // case 1, R5, R7
    SocialWorld sw;
    auto a = sw.join("Aldara");
    auto b = sw.join("Bran");

    add_friend(sw, a, "bran");  // case-insensitive name
    TF_CHECK(result(a) == SocialResult::SOCIAL_OK);
    auto added = take_friend_status(a);
    TF_CHECK(added && added->status == FriendStatus::FRIEND_ADDED);
    TF_CHECK(added && !added->mutual && !added->online);  // only A has B: "unknown"
    TF_CHECK(!sw.social().are_friends(*a, *b));

    add_friend(sw, b, "Aldara");
    auto back = take_friend_status(b);
    TF_CHECK(back && back->mutual && back->online && back->level == 20);
    auto seen = take_friend_status(a);  // A now sees B online
    TF_CHECK(seen && seen->status == FriendStatus::FRIEND_ONLINE && seen->name == "Bran");
    TF_CHECK(sw.social().are_friends(*a, *b));

    a.client.take_received();
    sw.leave(b);
    auto offline = take_friend_status(a);
    TF_CHECK(offline && offline->status == FriendStatus::FRIEND_OFFLINE);

    sw.join("Bran2");  // a stranger logging in tells A nothing
    TF_CHECK(!take_friend_status(a).has_value());
}

TF_TEST(social_friend_not_found_hides_faction_and_self_is_refused) {  // case 15, R2, R4
    SocialWorld sw;
    auto a = sw.join("Aldara", Faction::seal, 7);
    sw.join("Velada", Faction::veil);
    sw.join("Alterna", Faction::seal, 7);  // same account as A

    add_friend(sw, a, "Velada");
    auto enemy = take_result(a);
    add_friend(sw, a, "Nadie");
    auto missing = take_result(a);
    TF_CHECK(enemy && missing && enemy->result == SocialResult::SOCIAL_NOT_FOUND);
    TF_CHECK(missing && missing->result == SocialResult::SOCIAL_NOT_FOUND);

    add_friend(sw, a, "Aldara");
    TF_CHECK(result(a) == SocialResult::SOCIAL_SELF);
    add_friend(sw, a, "Alterna");
    TF_CHECK(result(a) == SocialResult::SOCIAL_SELF);
}

TF_TEST(social_friend_list_limit_is_50) {  // case 9, R1
    SocialWorld sw("Social.FriendAddsPerMinute = 100\n");
    auto a = sw.join("Aldara");
    for (int i = 0; i < 51; ++i) sw.join("Amigo" + std::string(1, static_cast<char>('a' + i / 26)) + std::string(1, static_cast<char>('a' + i % 26)));
    for (int i = 0; i < 50; ++i) {
        add_friend(sw, a, "Amigo" + std::string(1, static_cast<char>('a' + i / 26)) + std::string(1, static_cast<char>('a' + i % 26)));
        TF_CHECK(result(a) == SocialResult::SOCIAL_OK);
    }
    add_friend(sw, a, "Amigoby");  // the 51st
    TF_CHECK(result(a) == SocialResult::SOCIAL_LIST_FULL);
    add_friend(sw, a, "Amigoaa");
    TF_CHECK(result(a) == SocialResult::SOCIAL_ALREADY);
}

TF_TEST(social_friend_adds_are_throttled_and_notes_limited) {  // R8
    SocialWorld sw("Social.FriendAddsPerMinute = 2\n");
    auto a = sw.join("Aldara");
    sw.join("Bran");
    add_friend(sw, a, "Bran", std::string(49, 'x'));
    TF_CHECK(result(a) == SocialResult::SOCIAL_INVALID);
    add_friend(sw, a, "Bran", std::string(48, 'x'));
    TF_CHECK(result(a) == SocialResult::SOCIAL_OK);
    add_friend(sw, a, "Bran");
    TF_CHECK(result(a) == SocialResult::SOCIAL_ALREADY);  // the second attempt in this minute
    add_friend(sw, a, "Bran");
    TF_CHECK(result(a) == SocialResult::SOCIAL_THROTTLED);
}

TF_TEST(social_friend_offline_character_is_found_in_the_database) {
    SocialWorld sw;
    auto a = sw.join("Aldara");
    auto b = sw.join("Bran");
    add_friend(sw, b, "Aldara");  // written at once
    sw.leave(b);

    add_friend(sw, a, "BRAN");
    TF_CHECK(result(a) == SocialResult::SOCIAL_OK);
    auto added = take_friend_status(a);
    TF_CHECK(added && added->name == "Bran" && added->mutual && !added->online);
}

TF_TEST(social_friend_appear_offline_hides_the_status) {  // case 2, R6
    SocialWorld sw;
    auto a = sw.join("Aldara");
    auto b = sw.join("Bran");
    add_friend(sw, a, "Bran");
    add_friend(sw, b, "Aldara");
    a.client.take_received();

    send(sw, b, Opcode::CMSG_SET_APPEAR_OFFLINE, [](ByteBuffer& w) { w.write_u8(1); });
    TF_CHECK(result(b) == SocialResult::SOCIAL_OK);
    auto offline = take_friend_status(a);
    TF_CHECK(offline && offline->status == FriendStatus::FRIEND_OFFLINE);
    TF_CHECK(sw.social().appears_offline(*b));

    // Logging out and in while appearing offline tells nothing.
    sw.leave(b);
    TF_CHECK(!take_friend_status(a).has_value());
}

TF_TEST(social_the_client_is_told_whether_it_appears_offline) {  // R6: the option is a check box
    SocialWorld sw;
    auto a = sw.join("Aldara");
    auto told = [](Character& c) {
        auto packet = c.client.expect(Opcode::SMSG_APPEAR_OFFLINE);
        return packet ? static_cast<int>(packet->payload.read_u8().value_or(9)) : -1;
    };
    TF_CHECK_EQ(told(a), 0);  // when entering
    send(sw, a, Opcode::CMSG_SET_APPEAR_OFFLINE, [](ByteBuffer& w) { w.write_u8(1); });
    TF_CHECK_EQ(told(a), 1);
    a.client.take_received();
    sw.tw.world().events().publish(PlayerEnteredWorld{a.player->guid(), false, true});  // comes back to the same body
    TF_CHECK_EQ(told(a), 1);
}

TF_TEST(social_ignore_works_across_factions_and_removes_the_friend) {  // R3, R9
    SocialWorld sw;
    auto a = sw.join("Aldara");
    auto b = sw.join("Bran");
    auto v = sw.join("Velada", Faction::veil);

    send_name(sw, a, Opcode::CMSG_ADD_IGNORE, "Velada");
    TF_CHECK(result(a) == SocialResult::SOCIAL_OK);
    TF_CHECK(sw.social().is_ignoring(*a, *v));
    TF_CHECK(!sw.social().is_ignoring(*v, *a));
    send_name(sw, a, Opcode::CMSG_ADD_IGNORE, "Velada");
    TF_CHECK(result(a) == SocialResult::SOCIAL_ALREADY);

    add_friend(sw, a, "Bran");
    add_friend(sw, b, "Aldara");
    TF_CHECK(sw.social().are_friends(*a, *b));
    b.client.take_received();
    send_name(sw, a, Opcode::CMSG_ADD_IGNORE, "Bran");
    TF_CHECK(!sw.social().are_friends(*a, *b));
    TF_CHECK(sw.social().is_ignoring(*a, *b));
    auto gone = take_friend_status(b);  // B stops seeing A
    TF_CHECK(gone && gone->status == FriendStatus::FRIEND_OFFLINE);

    send_guid(sw, a, Opcode::CMSG_DEL_IGNORE, b->guid());
    TF_CHECK(result(a) == SocialResult::SOCIAL_OK);
    TF_CHECK(!sw.social().is_ignoring(*a, *b));
    send_guid(sw, a, Opcode::CMSG_DEL_IGNORE, b->guid());
    TF_CHECK(result(a) == SocialResult::SOCIAL_NOT_IN_LIST);
}

TF_TEST(social_friend_list_is_sent_on_entering_the_world) {  // R11
    SocialWorld sw;
    auto a = sw.join("Aldara");
    auto packet = a.client.expect(Opcode::SMSG_FRIEND_LIST);
    TF_CHECK(packet.has_value());
    if (packet) {
        ByteBuffer b(std::span(packet->payload.data()));
        TF_CHECK_EQ(b.read_u8().value_or(9), 0);  // no friends
        TF_CHECK_EQ(b.read_u8().value_or(9), 0);  // no ignored
    }
}

TF_TEST(social_persist_contacts_through_the_character_part) {  // S6
    SocialWorld sw;
    auto a = sw.join("Aldara");
    auto b = sw.join("Bran");
    auto v = sw.join("Velada", Faction::veil);
    add_friend(sw, a, "Bran", "del gremio");
    add_friend(sw, b, "Aldara");
    send_name(sw, a, Opcode::CMSG_ADD_IGNORE, "Velada");
    send(sw, a, Opcode::CMSG_SET_APPEAR_OFFLINE, [](ByteBuffer& w) { w.write_u8(1); });
    const auto a_guid = a->guid();
    const auto b_guid = b->guid();
    sw.leave(a);
    sw.leave(b);

    const CharacterPart* part = nullptr;
    for (const auto& p : sw.tw.world().characters().parts()) {
        if (p.name == "s15_social") part = &p;
    }
    TF_CHECK(part != nullptr);
    if (!part) return;
    Player loaded(a_guid);
    part->load(sw.tw.characters_db(), a_guid)(loaded);
    const auto* state = loaded.get<SocialState>();
    TF_CHECK(state != nullptr);
    if (!state) return;
    TF_CHECK_EQ(state->contacts.size(), 2u);
    auto friend_it = state->contacts.find(b_guid);
    TF_CHECK(friend_it != state->contacts.end());
    if (friend_it != state->contacts.end()) {
        TF_CHECK(friend_it->second.is_friend && friend_it->second.reverse_friend);
        TF_CHECK_EQ(friend_it->second.note, std::string("del gremio"));
        TF_CHECK_EQ(friend_it->second.name, std::string("Bran"));
    }
    auto ignored = state->contacts.find(v->guid());
    TF_CHECK(ignored != state->contacts.end() && ignored->second.ignored);
    TF_CHECK(state->appear_offline);
}
