// System 14 through the opcodes, with TestWorld: who receives each kind of
// chat and in what language (docs/sistemas/14-chat.md, R4-R17, R47).
#include "game/systems/s14_chat/tests/chat_fixture.hpp"
#include "game/core/contracts/s14_chat.hpp"
#include "tests/tf_test.hpp"

using namespace tf;
using namespace tf::s14::test;
using tf::test::FakeClient;
using tf::test::TestWorld;

TF_TEST(chat_say_reaches_20_tiles_but_not_20_1_nor_another_map) {
    TestWorld tw({"s14_chat"});
    TF_CHECK(tw.installed_ok());
    auto a = tw.connect();
    auto b = tw.connect();
    auto c = tw.connect();
    auto d = tw.connect();
    tw.spawn_player(a, {.name = "Aldara", .position = at(10)});
    tw.spawn_player(b, {.name = "Bran", .position = at(30), .account_id = 2});
    tw.spawn_player(c, {.name = "Ciro", .position = at(30.1f), .account_id = 3});
    tw.spawn_player(d, {.name = "Duna", .position = at(10, 0, 1), .account_id = 4});

    send_chat(a, ChatMsgType::CHAT_MSG_SAY, "Hola a todos");
    tw.tick();
    auto heard = b.expect(Opcode::SMSG_MESSAGECHAT);
    TF_CHECK(heard.has_value());
    if (heard) {
        const auto line = read_chat(*heard);
        TF_CHECK(line.type == ChatMsgType::CHAT_MSG_SAY);
        TF_CHECK_EQ(line.sender_name, std::string("Aldara"));
        TF_CHECK_EQ(line.text, std::string("Hola a todos"));
        TF_CHECK(!line.garbled);
        TF_CHECK(line.message_id != 0u);
    }
    TF_CHECK_EQ(a.count(Opcode::SMSG_MESSAGECHAT), 1u);  // the speaker sees it too
    TF_CHECK_EQ(c.count(Opcode::SMSG_MESSAGECHAT), 0u);
    TF_CHECK_EQ(d.count(Opcode::SMSG_MESSAGECHAT), 0u);
}

TF_TEST(chat_yell_reaches_80_tiles_but_not_80_1) {
    TestWorld tw({"s14_chat"});
    auto a = tw.connect();
    auto b = tw.connect();
    auto c = tw.connect();
    tw.spawn_player(a, {.name = "Aldara", .position = at(0)});
    tw.spawn_player(b, {.name = "Bran", .position = at(80), .account_id = 2});
    tw.spawn_player(c, {.name = "Ciro", .position = at(80.1f), .account_id = 3});
    send_chat(a, ChatMsgType::CHAT_MSG_YELL, "Al ataque");
    tw.tick();
    TF_CHECK_EQ(b.count(Opcode::SMSG_MESSAGECHAT), 1u);
    TF_CHECK_EQ(c.count(Opcode::SMSG_MESSAGECHAT), 0u);
}

TF_TEST(chat_language_other_faction_gets_a_stable_conversion) {
    TestWorld tw({"s14_chat"});
    auto seal = tw.connect();
    auto veil = tw.connect();
    tw.spawn_player(seal, {.name = "Aldara", .faction = Faction::seal, .position = at(0)});
    tw.spawn_player(veil, {.name = "Bran", .faction = Faction::veil, .position = at(5), .account_id = 2});

    send_chat(seal, ChatMsgType::CHAT_MSG_SAY, "vamos a la brecha del norte");
    tw.tick();
    tw.advance(std::chrono::seconds(31));  // past the repetition window
    send_chat(seal, ChatMsgType::CHAT_MSG_SAY, "vamos a la brecha del norte");
    tw.tick();
    auto first = veil.expect(Opcode::SMSG_MESSAGECHAT);
    auto second = veil.expect(Opcode::SMSG_MESSAGECHAT);
    TF_CHECK(first && second);
    if (first && second) {
        const auto one = read_chat(*first);
        const auto two = read_chat(*second);
        TF_CHECK(one.garbled);
        TF_CHECK_EQ(one.text, two.text);
        TF_CHECK(one.text.find("brecha") == std::string::npos);
        TF_CHECK_EQ(s14::split_words(one.text).size(), 6u);
        TF_CHECK(one.message_id != two.message_id);
    }
    auto own = seal.expect(Opcode::SMSG_MESSAGECHAT);  // same faction: the original
    TF_CHECK(own && read_chat(*own).text == "vamos a la brecha del norte" && !read_chat(*own).garbled);

    seal.take_received();
    send_chat(seal, ChatMsgType::CHAT_MSG_EMOTE, "mira el horizonte");
    tw.tick();
    auto emote = veil.expect(Opcode::SMSG_MESSAGECHAT);
    TF_CHECK(emote.has_value());
    if (emote) {
        const auto line = read_chat(*emote);
        TF_CHECK(line.type == ChatMsgType::CHAT_MSG_EMOTE);
        TF_CHECK(line.garbled);
        TF_CHECK_EQ(line.text, std::string("hace gestos extraños."));
    }
}

TF_TEST(chat_whisper_delivers_and_informs_the_sender_with_the_same_id) {
    TestWorld tw({"s14_chat"});
    auto a = tw.connect();
    auto b = tw.connect();
    tw.spawn_player(a, {.name = "Aldara", .position = at(0)});
    auto& bran = tw.spawn_player(b, {.name = "Bran", .position = at(500), .account_id = 2});

    send_chat(a, ChatMsgType::CHAT_MSG_WHISPER, "nos vemos en la plaza", "bRaN");
    tw.tick();
    auto received = b.expect(Opcode::SMSG_MESSAGECHAT);
    auto inform = a.expect(Opcode::SMSG_MESSAGECHAT);
    TF_CHECK(received && inform);
    if (received && inform) {
        const auto r = read_chat(*received);
        const auto i = read_chat(*inform);
        TF_CHECK(r.type == ChatMsgType::CHAT_MSG_WHISPER);
        TF_CHECK_EQ(r.sender_name, std::string("Aldara"));
        TF_CHECK(i.type == ChatMsgType::CHAT_MSG_WHISPER_INFORM);
        TF_CHECK_EQ(i.sender_guid, bran.guid().raw);
        TF_CHECK_EQ(r.message_id, i.message_id);
    }

    // R11: an empty target answers the last one who whispered us.
    send_chat(b, ChatMsgType::CHAT_MSG_WHISPER, "voy para alla", "");
    tw.tick();
    auto reply = a.expect(Opcode::SMSG_MESSAGECHAT);
    TF_CHECK(reply && read_chat(*reply).sender_name == "Bran");

    b.take_received();
    send_chat(a,ChatMsgType::CHAT_MSG_WHISPER, "y tu quien eres", "");  // R11 again: Bran was the last to whisper Aldara
    tw.tick();
    TF_CHECK_EQ(b.count(Opcode::SMSG_MESSAGECHAT), 1u);

    auto c = tw.connect();
    tw.spawn_player(c, {.name = "Ciro", .account_id = 3});
    send_chat(c, ChatMsgType::CHAT_MSG_WHISPER, "hola", "");
    tw.tick();
    auto none = c.expect(Opcode::SMSG_CHAT_RESTRICTED);
    TF_CHECK(none && read_restricted(*none).reason == ChatRestriction::CHAT_RESTRICTED_NO_REPLY_TARGET);
}

TF_TEST(chat_whisper_refusals_are_identical_byte_for_byte) {
    TestWorld tw({"s14_chat"});
    auto social = std::make_shared<FakeSocial>();
    auto accounts = std::make_shared<FakeAccounts>();
    tw.world().services().provide<ISocial>(social);
    tw.world().services().provide<IAccounts>(accounts);

    auto a = tw.connect();
    auto& aldara = tw.spawn_player(a, {.name = "Aldara"});
    auto v = tw.connect();
    tw.spawn_player(v, {.name = "Velo", .faction = Faction::veil, .account_id = 2});
    auto i = tw.connect();
    auto& ignorer = tw.spawn_player(i, {.name = "Ignora", .account_id = 3});
    auto p = tw.connect();
    auto& minor = tw.spawn_player(p, {.name = "Menor", .account_id = 4});
    social->ignoring.insert({ignorer.guid().raw, aldara.guid().raw});
    accounts->protected_accounts.insert(4);

    std::vector<std::vector<std::uint8_t>> answers;
    // Missing, other faction, ignoring and protected without friendship.
    for (const char* name : {"Nadie", "Velo", "Ignora", "Menor"}) {
        send_chat(a, ChatMsgType::CHAT_MSG_WHISPER, std::string("hola ") + name, name);
        tw.tick();
        auto refused = a.expect(Opcode::SMSG_CHAT_PLAYER_NOT_AVAILABLE);
        TF_CHECK(refused.has_value());
        if (refused) answers.push_back(refused->payload.data());
        TF_CHECK_EQ(a.count(Opcode::SMSG_MESSAGECHAT), 0u);
    }
    TF_CHECK_EQ(v.count(Opcode::SMSG_MESSAGECHAT), 0u);
    TF_CHECK_EQ(i.count(Opcode::SMSG_MESSAGECHAT), 0u);
    TF_CHECK_EQ(p.count(Opcode::SMSG_MESSAGECHAT), 0u);
    // Each answer only carries the name as typed: same length and layout, no hint of the reason.
    TF_CHECK_EQ(answers.size(), 4u);

    // Same typed name, different reasons: byte for byte equal.
    std::vector<std::vector<std::uint8_t>> same_name;
    const auto probe = [&](const std::string& target) {
        send_chat(a, ChatMsgType::CHAT_MSG_WHISPER, "prueba " + std::to_string(same_name.size()), target);
        tw.tick();
        auto refused = a.expect(Opcode::SMSG_CHAT_PLAYER_NOT_AVAILABLE);
        if (refused) same_name.push_back(refused->payload.data());
    };
    tw.advance(std::chrono::seconds(11));
    minor.name = "Objetivo";
    probe("Objetivo");  // protected, not a friend
    minor.name = "Menor";
    ignorer.name = "Objetivo";
    probe("Objetivo");  // ignoring
    ignorer.name = "Ignora";
    probe("Objetivo");  // nobody with that name
    TF_CHECK_EQ(same_name.size(), 3u);
    if (same_name.size() == 3u) {
        TF_CHECK(same_name[0] == same_name[1]);
        TF_CHECK(same_name[1] == same_name[2]);
    }

    // Mutual friends may whisper a protected account.
    social->friends.insert({minor.guid().raw, aldara.guid().raw});
    social->friends.insert({aldara.guid().raw, minor.guid().raw});
    send_chat(a, ChatMsgType::CHAT_MSG_WHISPER, "hola amiga", "Menor");
    tw.tick();
    TF_CHECK_EQ(p.count(Opcode::SMSG_MESSAGECHAT), 1u);
}

TF_TEST(chat_faction_reaches_the_whole_faction_only) {
    TestWorld tw({"s14_chat"});
    auto a = tw.connect();
    auto b = tw.connect();
    auto c = tw.connect();
    tw.spawn_player(a, {.name = "Aldara", .position = at(0)});
    tw.spawn_player(b, {.name = "Bran", .position = at(9000, 0, 3), .account_id = 2});
    tw.spawn_player(c, {.name = "Ciro", .faction = Faction::veil, .account_id = 3});
    send_chat(a, ChatMsgType::CHAT_MSG_FACTION, "reunion en la capital");
    tw.tick();
    TF_CHECK_EQ(b.count(Opcode::SMSG_MESSAGECHAT), 1u);
    TF_CHECK_EQ(c.count(Opcode::SMSG_MESSAGECHAT), 0u);
}

TF_TEST(chat_party_and_guild_need_social_and_membership) {
    TestWorld tw({"s14_chat"});
    auto a = tw.connect();
    auto b = tw.connect();
    auto c = tw.connect();
    auto& aldara = tw.spawn_player(a, {.name = "Aldara"});
    auto& bran = tw.spawn_player(b, {.name = "Bran", .position = at(900), .account_id = 2});
    tw.spawn_player(c, {.name = "Ciro", .account_id = 3});

    send_chat(a, ChatMsgType::CHAT_MSG_PARTY, "sin sistema social");
    tw.tick();
    auto unavailable = a.expect(Opcode::SMSG_CHAT_RESTRICTED);
    TF_CHECK(unavailable && read_restricted(*unavailable).reason == ChatRestriction::CHAT_RESTRICTED_UNAVAILABLE);

    auto social = std::make_shared<FakeSocial>();
    tw.world().services().provide<ISocial>(social);
    send_chat(a, ChatMsgType::CHAT_MSG_PARTY, "sin grupo");
    tw.tick();
    auto no_group = a.expect(Opcode::SMSG_CHAT_RESTRICTED);
    TF_CHECK(no_group && read_restricted(*no_group).reason == ChatRestriction::CHAT_RESTRICTED_NOT_IN_GROUP);

    social->group_of[aldara.guid().raw] = 7;
    social->group_of[bran.guid().raw] = 7;
    social->guild_of[aldara.guid().raw] = 3;
    social->guild_of[bran.guid().raw] = 3;
    send_chat(a, ChatMsgType::CHAT_MSG_PARTY, "al grupo");
    send_chat(a, ChatMsgType::CHAT_MSG_GUILD, "a la hermandad");
    tw.tick();
    TF_CHECK_EQ(b.count(Opcode::SMSG_MESSAGECHAT), 2u);
    TF_CHECK_EQ(c.count(Opcode::SMSG_MESSAGECHAT), 0u);

    // R17: the ignore list hides any channel.
    social->ignoring.insert({bran.guid().raw, aldara.guid().raw});
    b.take_received();
    send_chat(a, ChatMsgType::CHAT_MSG_PARTY, "me oyes");
    tw.tick();
    TF_CHECK_EQ(b.count(Opcode::SMSG_MESSAGECHAT), 0u);
}

TF_TEST(chat_zone_and_trade_channels_follow_zones_and_capitals) {
    TestWorld tw({"s14_chat"});
    auto a = tw.connect();
    tw.spawn_player(a, {.name = "Aldara", .position = at(50)});  // zone 1

    send_chat(a, ChatMsgType::CHAT_MSG_CHANNEL, "general sin zonas", "", 1);
    tw.tick();
    auto no_zones = a.expect(Opcode::SMSG_CHAT_RESTRICTED);
    TF_CHECK(no_zones && read_restricted(*no_zones).reason == ChatRestriction::CHAT_RESTRICTED_UNAVAILABLE);

    tw.world().services().provide<IZones>(std::make_shared<FakeZones>());
    auto same_zone = tw.connect();
    auto other_zone = tw.connect();
    auto capital_a = tw.connect();
    auto capital_b = tw.connect();
    auto veil = tw.connect();
    tw.spawn_player(same_zone, {.name = "Bran", .position = at(90), .account_id = 2});
    tw.spawn_player(other_zone, {.name = "Ciro", .position = at(400), .account_id = 3});
    auto& in_capital = tw.spawn_player(capital_a, {.name = "Duna", .position = at(150), .account_id = 4});
    tw.spawn_player(capital_b, {.name = "Eloy", .position = at(250), .account_id = 5});
    tw.spawn_player(veil, {.name = "Fia", .faction = Faction::veil, .position = at(60), .account_id = 6});

    tw.advance(std::chrono::seconds(11));
    send_chat(a, ChatMsgType::CHAT_MSG_CHANNEL, "alguien por aqui", "", 1);
    tw.tick();
    auto general = same_zone.expect(Opcode::SMSG_MESSAGECHAT);
    TF_CHECK(general && read_chat(*general).channel_id == 1u);
    TF_CHECK_EQ(other_zone.count(Opcode::SMSG_MESSAGECHAT), 0u);
    TF_CHECK_EQ(veil.count(Opcode::SMSG_MESSAGECHAT), 0u);

    // R14: trade only from inside a capital of your faction; joined between capitals.
    tw.advance(std::chrono::seconds(11));
    send_chat(a, ChatMsgType::CHAT_MSG_CHANNEL, "vendo espada", "", 2);
    tw.tick();
    auto outside = a.expect(Opcode::SMSG_CHAT_RESTRICTED);
    TF_CHECK(outside && read_restricted(*outside).reason == ChatRestriction::CHAT_RESTRICTED_NOT_IN_TRADE_AREA);

    send_chat(capital_a, ChatMsgType::CHAT_MSG_CHANNEL, "vendo espada", "", 2);
    tw.tick();
    TF_CHECK_EQ(capital_b.count(Opcode::SMSG_MESSAGECHAT), 1u);
    TF_CHECK_EQ(same_zone.count(Opcode::SMSG_MESSAGECHAT), 0u);
    TF_CHECK_EQ(other_zone.count(Opcode::SMSG_MESSAGECHAT), 0u);  // capital of the Veil

    // R15: defense is read-only for players.
    tw.advance(std::chrono::seconds(11));
    send_chat(capital_a, ChatMsgType::CHAT_MSG_CHANNEL, "ayuda", "", 3);
    tw.tick();
    auto read_only = capital_a.expect(Opcode::SMSG_CHAT_RESTRICTED);
    TF_CHECK(read_only && read_restricted(*read_only).reason == ChatRestriction::CHAT_RESTRICTED_READ_ONLY_CHANNEL);

    // Leaving a channel: no longer receives it, and cannot write in it.
    capital_b.send(Opcode::CMSG_LEAVE_CHANNEL, [](ByteBuffer& b) { b.write_u32(2); });
    tw.tick();
    TF_CHECK_EQ(capital_b.count(Opcode::SMSG_CHANNEL_NOTIFY), 1u);
    capital_b.take_received();
    tw.advance(std::chrono::seconds(11));
    send_chat(capital_a, ChatMsgType::CHAT_MSG_CHANNEL, "compro escudo", "", 2);
    send_chat(capital_b, ChatMsgType::CHAT_MSG_CHANNEL, "vendo escudo", "", 2);
    tw.tick();
    TF_CHECK_EQ(capital_b.count(Opcode::SMSG_MESSAGECHAT), 0u);
    TF_CHECK_EQ(capital_b.count(Opcode::SMSG_CHANNEL_NOTIFY), 1u);  // not a member
    TF_CHECK(in_capital.get<s14::ChatState>() != nullptr);

    // R13: changing zone notifies the zone channels.
    other_zone.take_received();
    tw.world().events().publish(ZoneChanged{tw.world().find_player_by_name("Ciro")->guid(), 4, 1});
    TF_CHECK_EQ(other_zone.count(Opcode::SMSG_CHANNEL_NOTIFY), 2u);  // general and defense
}

TF_TEST(chat_system_messages_reach_one_or_everyone) {
    TestWorld tw({"s14_chat"});
    auto a = tw.connect();
    auto b = tw.connect();
    auto& aldara = tw.spawn_player(a, {.name = "Aldara"});
    tw.spawn_player(b, {.name = "Bran", .faction = Faction::veil, .account_id = 2});
    auto* chat = tw.world().services().get<IChat>();
    TF_CHECK(chat != nullptr);
    if (!chat) return;
    chat->send_system(aldara, "Bienvenida");
    chat->broadcast_system("El reino se reinicia", Faction::none);
    chat->broadcast_system("Solo el Velo", Faction::veil);
    TF_CHECK_EQ(a.count(Opcode::SMSG_SERVER_MESSAGE), 2u);
    TF_CHECK_EQ(b.count(Opcode::SMSG_SERVER_MESSAGE), 2u);

    tw.world().services().provide<IZones>(std::make_shared<FakeZones>());
    chat->send_defense(1, Faction::seal, "Atacan la Brecha");
    TF_CHECK_EQ(a.count(Opcode::SMSG_SERVER_MESSAGE), 3u);
    TF_CHECK_EQ(b.count(Opcode::SMSG_SERVER_MESSAGE), 2u);
}

// 08: a boss speaks. Everybody close understands it, whatever its faction.
TF_TEST(chat_creatures_speak_to_everybody_near) {
    TestWorld tw({"s14_chat"});
    auto a = tw.connect();
    auto b = tw.connect();
    tw.spawn_player(a, {.name = "Aldara", .faction = Faction::seal, .position = at(15)});
    tw.spawn_player(b, {.name = "Bran", .faction = Faction::veil, .position = at(30), .account_id = 2});
    Creature& boss = tw.world().add_creature(std::make_unique<Creature>(ObjectGuid::make(GuidType::creature, 1)));
    boss.position = at(0);
    auto* chat = tw.world().services().get<IChat>();
    chat->creature_say(boss, "Capitán", "Remad", false);
    TF_CHECK(a.expect(Opcode::SMSG_MESSAGECHAT).has_value());
    TF_CHECK(!b.expect(Opcode::SMSG_MESSAGECHAT).has_value());
    chat->creature_say(boss, "Capitán", "¡Remad!", true);
    auto heard = b.expect(Opcode::SMSG_MESSAGECHAT);
    TF_CHECK(heard.has_value());
    if (!heard) return;
    const auto line = read_chat(*heard);
    TF_CHECK(line.type == ChatMsgType::CHAT_MSG_YELL && line.sender_name == "Capitán" && line.text == "¡Remad!" && !line.garbled);
}
