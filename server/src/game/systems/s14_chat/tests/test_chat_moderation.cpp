// System 14: limits, filter, mute, commands, privacy and the moderation log
// (docs/sistemas/14-chat.md, R1-R3, R20-R29, R40-R42).
#include "common/log.hpp"
#include "common/metrics.hpp"
#include "game/systems/s14_chat/tests/chat_fixture.hpp"
#include "tests/tf_test.hpp"

#include <sstream>

using namespace tf;
using namespace tf::s14::test;
using tf::test::TestWorld;

namespace {

std::int64_t count_rows(TestWorld& tw, const std::string& where = "1") {
    auto q = tw.characters_db().prepare("SELECT COUNT(*) FROM chat_moderation_log WHERE " + where);
    return q.step() ? q.column_int(0) : -1;
}

}  // namespace

TF_TEST(chat_message_is_dropped_outside_the_world) {
    TestWorld tw({"s14_chat"});
    auto client = tw.connect();
    client.session().set_state(SessionState::authenticated);
    send_chat(client, ChatMsgType::CHAT_MSG_SAY, "hola");
    tw.tick();
    TF_CHECK(client.take_received().empty());
}

TF_TEST(chat_length_255_is_accepted_and_256_rejected) {
    TestWorld tw({"s14_chat"});
    auto a = tw.connect();
    tw.spawn_player(a, {.name = "Aldara"});
    std::string text;
    for (int i = 0; i < 255; ++i) text += (i % 2 == 0) ? "ñ" : "a";  // 255 characters, more bytes
    send_chat(a, ChatMsgType::CHAT_MSG_SAY, text);
    tw.tick();
    TF_CHECK_EQ(a.count(Opcode::SMSG_MESSAGECHAT), 1u);
    send_chat(a, ChatMsgType::CHAT_MSG_SAY, text + "b");
    tw.tick();
    auto too_long = a.expect(Opcode::SMSG_CHAT_RESTRICTED);
    TF_CHECK(too_long && read_restricted(*too_long).reason == ChatRestriction::CHAT_RESTRICTED_TOO_LONG);
    TF_CHECK_EQ(a.count(Opcode::SMSG_MESSAGECHAT), 1u);
}

TF_TEST(chat_invisible_only_text_is_discarded_and_controls_are_removed) {
    TestWorld tw({"s14_chat"});
    auto a = tw.connect();
    tw.spawn_player(a, {.name = "Aldara"});
    send_chat(a, ChatMsgType::CHAT_MSG_SAY, "\xE2\x80\x8B\xE2\x80\x8B");
    send_chat(a, ChatMsgType::CHAT_MSG_SAY, std::string("ho\x07la\xE2\x80\xAE"));
    tw.tick();
    auto packets = a.take_received();
    TF_CHECK_EQ(packets.size(), 1u);
    if (packets.size() == 1u) TF_CHECK_EQ(read_chat(packets[0]).text, std::string("hola"));
}

TF_TEST(chat_invalid_type_is_rejected) {
    TestWorld tw({"s14_chat"});
    auto a = tw.connect();
    tw.spawn_player(a, {.name = "Aldara"});
    send_chat(a, ChatMsgType::CHAT_MSG_WHISPER_INFORM, "hola", "Aldara");
    send_chat(a, static_cast<ChatMsgType>(200), "hola");
    tw.tick();
    TF_CHECK_EQ(a.count(Opcode::SMSG_CHAT_RESTRICTED), 2u);
    TF_CHECK_EQ(a.count(Opcode::SMSG_MESSAGECHAT), 0u);
}

TF_TEST(chat_sixth_say_in_ten_seconds_is_throttled) {
    TestWorld tw({"s14_chat"});
    auto a = tw.connect();
    tw.spawn_player(a, {.name = "Aldara"});
    for (int i = 0; i < 5; ++i) {
        send_chat(a, ChatMsgType::CHAT_MSG_SAY, "mensaje " + std::to_string(i));
        tw.tick(std::chrono::milliseconds(1000));
    }
    send_chat(a, ChatMsgType::CHAT_MSG_SAY, "sexto");
    tw.tick();
    TF_CHECK_EQ(a.count(Opcode::SMSG_MESSAGECHAT), 5u);
    auto throttled = a.expect(Opcode::SMSG_CHAT_RESTRICTED);
    TF_CHECK(throttled.has_value());
    if (throttled) {
        const auto r = read_restricted(*throttled);
        TF_CHECK(r.reason == ChatRestriction::CHAT_RESTRICTED_THROTTLED);
        // first sent at 0 ms, now about 5 000 ms: 5 s left.
        TF_CHECK(r.seconds_left >= 5u && r.seconds_left <= 6u);
    }
}

TF_TEST(chat_repetition_within_30_seconds_is_rejected) {
    TestWorld tw({"s14_chat"});
    auto a = tw.connect();
    tw.spawn_player(a, {.name = "Aldara"});
    send_chat(a, ChatMsgType::CHAT_MSG_SAY, "compro lana");
    tw.tick();
    tw.advance(std::chrono::seconds(29));
    send_chat(a, ChatMsgType::CHAT_MSG_SAY, "COMPRO   lana");  // same after normalizing
    tw.tick();
    auto duplicate = a.expect(Opcode::SMSG_CHAT_RESTRICTED);
    TF_CHECK(duplicate && read_restricted(*duplicate).reason == ChatRestriction::CHAT_RESTRICTED_DUPLICATE);
    tw.advance(std::chrono::seconds(2));
    send_chat(a, ChatMsgType::CHAT_MSG_SAY, "compro lana");
    tw.tick();
    TF_CHECK_EQ(a.count(Opcode::SMSG_MESSAGECHAT), 2u);
}

TF_TEST(chat_filter_blocks_for_everyone_and_masks_mild_words) {
    TestWorld tw({"s14_chat"});
    auto a = tw.connect();
    auto b = tw.connect();
    tw.spawn_player(a, {.name = "Aldara"});
    tw.spawn_player(b, {.name = "Bran", .account_id = 2});
    send_chat(a, ChatMsgType::CHAT_MSG_SAY, "escribeme a pepe@correo.es");
    tw.tick();
    auto filtered = a.expect(Opcode::SMSG_CHAT_RESTRICTED);
    TF_CHECK(filtered && read_restricted(*filtered).reason == ChatRestriction::CHAT_RESTRICTED_FILTERED);
    TF_CHECK_EQ(b.count(Opcode::SMSG_MESSAGECHAT), 0u);

    send_chat(a, ChatMsgType::CHAT_MSG_SAY, "no seas t0nt0");
    tw.tick();
    auto masked = b.expect(Opcode::SMSG_MESSAGECHAT);
    TF_CHECK(masked && read_chat(*masked).text == "no seas *****");
}

TF_TEST(chat_mute_rejects_with_time_left_and_expires_alone) {
    TestWorld tw({"s14_chat"});
    auto accounts = std::make_shared<FakeAccounts>();
    tw.world().services().provide<IAccounts>(accounts);
    auto a = tw.connect();
    auto& aldara = tw.spawn_player(a, {.name = "Aldara", .account_id = 9});
    accounts->muted[9] = db::unix_now() + 600;

    auto* chat = tw.world().services().get<IChat>();
    TF_CHECK(chat && chat->is_muted(aldara));
    send_chat(a, ChatMsgType::CHAT_MSG_SAY, "me oyen");
    tw.tick();
    auto muted = a.expect(Opcode::SMSG_CHAT_RESTRICTED);
    TF_CHECK(muted.has_value());
    if (muted) {
        const auto r = read_restricted(*muted);
        TF_CHECK(r.reason == ChatRestriction::CHAT_RESTRICTED_MUTED);
        TF_CHECK(r.seconds_left > 590u && r.seconds_left <= 600u);
    }
    accounts->muted[9] = db::unix_now() - 1;  // expired: no reconnect needed
    send_chat(a, ChatMsgType::CHAT_MSG_SAY, "ya me oyen");
    tw.tick();
    TF_CHECK_EQ(a.count(Opcode::SMSG_MESSAGECHAT), 1u);
    TF_CHECK(chat && !chat->is_muted(aldara));
}

TF_TEST(chat_command_lines_go_to_system_19) {
    TestWorld tw({"s14_chat"});
    auto a = tw.connect();
    auto b = tw.connect();
    tw.spawn_player(a, {.name = "Aldara", .account_id = 5});
    tw.spawn_player(b, {.name = "Bran", .account_id = 2});

    // Without 19, a dot line is just chat.
    send_chat(a, ChatMsgType::CHAT_MSG_SAY, ".help");
    tw.tick();
    TF_CHECK_EQ(b.count(Opcode::SMSG_MESSAGECHAT), 1u);
    b.take_received();

    auto commands = std::make_shared<FakeCommands>();
    auto accounts = std::make_shared<FakeAccounts>();
    accounts->levels[5] = 2;
    tw.world().services().provide<ICommands>(commands);
    tw.world().services().provide<IAccounts>(accounts);
    send_chat(a, ChatMsgType::CHAT_MSG_SAY, ".help teleport");
    tw.tick();
    TF_CHECK_EQ(commands->executed.size(), 1u);
    if (!commands->executed.empty()) {
        TF_CHECK_EQ(commands->executed[0].first, std::string(".help teleport"));
        TF_CHECK_EQ(static_cast<int>(commands->executed[0].second), 2);
    }
    TF_CHECK_EQ(a.count(Opcode::SMSG_SERVER_MESSAGE), 1u);
    TF_CHECK_EQ(b.count(Opcode::SMSG_MESSAGECHAT), 0u);  // a command is never chat

    send_chat(a, ChatMsgType::CHAT_MSG_SAY, "...vaya");  // not a command for 19: chat
    tw.tick();
    TF_CHECK_EQ(b.count(Opcode::SMSG_MESSAGECHAT), 1u);
}

TF_TEST(chat_privacy_text_never_reaches_logs_or_metrics) {
    std::ostringstream captured;
    tf::log::init("tests", tf::log::Level::debug, &captured);
    {
        TestWorld tw({"s14_chat"});
        auto a = tw.connect();
        auto b = tw.connect();
        tw.spawn_player(a, {.name = "Aldara"});
        tw.spawn_player(b, {.name = "Bran", .faction = Faction::veil, .account_id = 2});
        int sent = 0;
        tw.world().events().subscribe<ChatMessageSent>([&](const ChatMessageSent&) { ++sent; });
        send_chat(a, ChatMsgType::CHAT_MSG_SAY, "contraseniasecreta zafiro");
        send_chat(a, ChatMsgType::CHAT_MSG_WHISPER, "susurrosecreto", "Nadie");
        send_chat(a, ChatMsgType::CHAT_MSG_FACTION, "llamame al 600123456");
        tw.tick();
        TF_CHECK_EQ(sent, 1);
        tw.world().services().get<IChat>()->broadcast_system("anuncio");
    }
    static std::ostringstream sink;  // back to a silent sink for the other tests
    tf::log::init("tests", tf::log::Level::debug, &sink);

    const auto logs = captured.str();
    TF_CHECK(logs.find("chat.message_accepted") != std::string::npos);  // the event is there...
    for (const char* secret : {"contraseniasecreta", "zafiro", "susurrosecreto", "600123456", "Nadie"}) {
        TF_CHECK(logs.find(secret) == std::string::npos);  // ...without text or names
    }
    for (const auto& [name, value] : metrics().take()) {
        TF_CHECK(name.find("zafiro") == std::string::npos);
        (void)value;
    }
}

TF_TEST(chat_moderation_log_keeps_accepted_and_blocked_messages) {
    TestWorld tw({"s14_chat"});
    auto a = tw.connect();
    auto b = tw.connect();
    tw.spawn_player(a, {.name = "Aldara"});
    tw.spawn_player(b, {.name = "Bran", .account_id = 2});
    send_chat(a, ChatMsgType::CHAT_MSG_SAY, "eres un t0nt0");
    send_chat(a, ChatMsgType::CHAT_MSG_WHISPER, "mi web es tienda.com", "Bran");
    tw.tick();
    auto line = b.expect(Opcode::SMSG_MESSAGECHAT);
    TF_CHECK(line.has_value());

    TF_CHECK_EQ(count_rows(tw), 2);
    if (line) {
        auto q = tw.characters_db().prepare(
            "SELECT text_original, text_delivered, filter_result, recipient_count FROM chat_moderation_log WHERE message_id = ?1");
        q.bind(1, static_cast<std::int64_t>(read_chat(*line).message_id));
        TF_CHECK(q.step());
        TF_CHECK_EQ(q.column_text(0), std::string("eres un t0nt0"));
        TF_CHECK_EQ(q.column_text(1), std::string("eres un *****"));
        TF_CHECK_EQ(q.column_int(2), 1);
        TF_CHECK_EQ(q.column_int(3), 2);
    }
    TF_CHECK_EQ(count_rows(tw, "filter_result = 2 AND text_delivered IS NULL AND target_character_guid IS NOT NULL"), 1);
}

TF_TEST(chat_moderation_log_purges_old_rows_but_keeps_held_ones) {
    TestWorld tw({"s14_chat"}, "Chat.ModerationLog.PurgeIntervalSeconds = 1\n");
    const auto now = db::unix_now();
    const auto old = now - 31 * 86'400;
    for (int id = 1; id <= 3; ++id) {
        tw.characters_db()
            .prepare("INSERT INTO chat_moderation_log (message_id, sent_at, chat_type, sender_character_guid,"
                     " sender_account_id, text_original, filter_result, hold_until) VALUES (?1, ?2, 0, 1, 1, 'x', 0, ?3)")
            .bind(1, id)
            .bind(2, id == 3 ? now : old)
            .bind(3, id == 2 ? now + 86'400 : 0)
            .run();
    }
    tw.characters_db().exec("UPDATE chat_moderation_log SET hold_until = NULL WHERE hold_until = 0");
    tw.advance(std::chrono::milliseconds(1100));
    TF_CHECK_EQ(count_rows(tw, "message_id = 1"), 0);  // 31 days old: purged
    TF_CHECK_EQ(count_rows(tw, "message_id = 2"), 1);  // 31 days old but held by a report
    TF_CHECK_EQ(count_rows(tw, "message_id = 3"), 1);  // recent
}

TF_TEST(chat_message_ids_grow_and_continue_after_the_log) {
    TestWorld tw({"s14_chat"});
    auto a = tw.connect();
    tw.spawn_player(a, {.name = "Aldara"});
    send_chat(a, ChatMsgType::CHAT_MSG_SAY, "uno");
    send_chat(a, ChatMsgType::CHAT_MSG_SAY, "dos");
    tw.tick();
    auto first = a.expect(Opcode::SMSG_MESSAGECHAT);
    auto second = a.expect(Opcode::SMSG_MESSAGECHAT);
    TF_CHECK(first && second);
    if (first && second) {
        const auto one = read_chat(*first).message_id;
        TF_CHECK_EQ(read_chat(*second).message_id, one + 1);
        TF_CHECK(one > (static_cast<std::uint64_t>(db::unix_now() - 5) << 20));
    }
}
