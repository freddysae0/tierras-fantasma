// Character screen of docs/sistemas/02-personajes.md: list, name check,
// creation and deletion (R1-R21), through the real opcodes.
#include "game/systems/s02_characters/tests/s02_test_helpers.hpp"

using namespace tf;
using namespace tf::test::s02;

TF_TEST(s02_create_human_warrior) {
    test::TestWorld tw({"s02_characters"}, kConfig);
    TF_CHECK(tw.installed_ok());
    auto client = authenticated(tw);
    auto reply = create(tw, client, "pEÑA", 1, 1, {1, 2, 0, 3, 4, 1});
    TF_CHECK(reply.result == CharCreateResult::CHAR_CREATE_SUCCESS);
    TF_CHECK(ObjectGuid{reply.guid}.type() == GuidType::player);
    const auto where = " FROM characters WHERE guid = " + counter_of(reply.guid);
    auto row = tw.characters_db().prepare("SELECT name, name_key, faction, level, at_login, map_id, state, hair_style" + where);
    TF_CHECK(row.step());
    TF_CHECK_EQ(row.column_text(0), std::string("Peña"));
    TF_CHECK_EQ(row.column_text(1), std::string("pena"));
    TF_CHECK_EQ(row.column_int(2), 1);   // Sello, deduced from the race
    TF_CHECK_EQ(row.column_int(3), 1);   // StartPlayerLevel
    TF_CHECK_EQ(row.column_int(4), 32);  // first login
    TF_CHECK_EQ(row.column_int(5), 1);   // start map of humans (provisional)
    TF_CHECK_EQ(row.column_int(6), 1);   // active
    TF_CHECK_EQ(row.column_int(7), 3);
}

TF_TEST(s02_create_name_in_use_without_accents_or_case) {
    test::TestWorld tw({"s02_characters"}, kConfig);
    auto client = authenticated(tw);
    TF_CHECK(create(tw, client, "Peña").result == CharCreateResult::CHAR_CREATE_SUCCESS);
    auto other = authenticated(tw, "otra");
    for (const char* name : {"Pena", "PENA", "Péña", "peña"}) {
        TF_CHECK(create(tw, other, name).result == CharCreateResult::CHAR_CREATE_NAME_IN_USE);
    }
}

TF_TEST(s02_create_rejects_forbidden_race_class) {
    test::TestWorld tw({"s02_characters"}, kConfig);
    auto client = authenticated(tw);
    // Dwarf mage, orc paladin, undead hunter (docs/lore/razas.md) and unknown ids.
    const std::pair<int, int> pairs[] = {{2, 7}, {5, 2}, {8, 3}, {9, 1}, {1, 11}, {0, 0}};
    for (auto [race, klass] : pairs) {
        TF_CHECK(create(tw, client, "Aldara", static_cast<std::uint8_t>(race), static_cast<std::uint8_t>(klass)).result ==
                 CharCreateResult::CHAR_CREATE_INVALID_RACE_CLASS);
    }
    TF_CHECK(create(tw, client, "Aldara", 8, 2).result == CharCreateResult::CHAR_CREATE_SUCCESS);  // undead paladin exists
}

TF_TEST(s02_create_checks_appearance_then_name) {
    test::TestWorld tw({"s02_characters"}, kConfig);
    auto client = authenticated(tw);
    TF_CHECK(create(tw, client, "Aldara", 1, 1, {0, 0, 0, 6, 0, 0}).result == CharCreateResult::CHAR_CREATE_INVALID_APPEARANCE);
    TF_CHECK(create(tw, client, "Al dara", 1, 1, {0, 0, 0, 6, 0, 0}).result == CharCreateResult::CHAR_CREATE_INVALID_APPEARANCE);
    TF_CHECK(create(tw, client, "Al dara").result == CharCreateResult::CHAR_NAME_INVALID_CHARACTERS);
    TF_CHECK(create(tw, client, "A").result == CharCreateResult::CHAR_NAME_INVALID_LENGTH);
    TF_CHECK(create(tw, client, "Aaaron").result == CharCreateResult::CHAR_NAME_THREE_CONSECUTIVE);
    TF_CHECK(create(tw, client, "Admin").result == CharCreateResult::CHAR_NAME_RESERVED);
    TF_CHECK(create(tw, client, "Joderes").result == CharCreateResult::CHAR_NAME_PROFANE);
}

TF_TEST(s02_create_with_extra_fields_closes_the_session) {
    test::TestWorld tw({"s02_characters"}, kConfig);
    auto client = authenticated(tw);
    client.send(Opcode::CMSG_CHAR_CREATE, [](ByteBuffer& b) {
        b.write_string("Aldara");
        for (int i = 0; i < 8; ++i) b.write_u8(i < 2 ? 1 : 0);
        b.write_u8(60);  // a "level" the client must never send
    });
    tw.tick();
    TF_CHECK(client.session().close_requested());
    auto reason = first_u8(client, Opcode::SMSG_SESSION_CLOSED);
    TF_CHECK(reason.has_value() && *reason == static_cast<std::uint8_t>(SessionCloseReason::PROTOCOL_ERROR));
    TF_CHECK_EQ(db_int(tw, "SELECT COUNT(*) FROM characters"), 0);
}

TF_TEST(s02_create_realm_limit_and_soft_deleted_free_a_slot) {
    test::TestWorld tw({"s02_characters"}, kConfig);
    auto client = authenticated(tw);
    std::vector<std::uint64_t> guids;
    for (char c = 'a'; c < 'a' + 10; ++c) {
        auto reply = create(tw, client, std::string("Per") + c);
        TF_CHECK(reply.result == CharCreateResult::CHAR_CREATE_SUCCESS);
        guids.push_back(reply.guid);
    }
    TF_CHECK(create(tw, client, "Perz").result == CharCreateResult::CHAR_CREATE_SERVER_LIMIT);

    // A recoverable deleted character does not use a slot (R3).
    tw.characters_db().exec("UPDATE characters SET level = 10 WHERE guid = " + counter_of(guids[0]));
    client.send(Opcode::CMSG_CHAR_DELETE, [&](ByteBuffer& b) {
        b.write_u64(guids[0]);
        b.write_string("BORRAR");
    });
    tw.tick();
    TF_CHECK(first_u8(client, Opcode::SMSG_CHAR_DELETE) == static_cast<std::uint8_t>(CharDeleteResult::CHAR_DELETE_SUCCESS));
    TF_CHECK(create(tw, client, "Perz").result == CharCreateResult::CHAR_CREATE_SUCCESS);
}

TF_TEST(s02_create_rate_limited) {
    test::TestWorld tw({"s02_characters"}, "Characters.CreatesPerHour = 2\n");
    auto client = authenticated(tw);
    TF_CHECK(create(tw, client, "Uno").result == CharCreateResult::CHAR_CREATE_SUCCESS);
    TF_CHECK(create(tw, client, "Dos").result == CharCreateResult::CHAR_CREATE_SUCCESS);
    TF_CHECK(create(tw, client, "Tres").result == CharCreateResult::CHAR_CREATE_RATE_LIMITED);
}

TF_TEST(s02_name_check_rules_and_limits) {
    test::TestWorld tw({"s02_characters"}, kConfig);
    auto client = authenticated(tw);
    TF_CHECK(create(tw, client, "Peña").result == CharCreateResult::CHAR_CREATE_SUCCESS);
    auto check = [&](const std::string& name) {
        client.send(Opcode::CMSG_CHAR_NAME_CHECK, [&](ByteBuffer& b) { b.write_string(name); });
        tw.tick();
        auto result = first_u8(client, Opcode::SMSG_CHAR_NAME_CHECK);
        TF_CHECK(result.has_value());
        tw.advance(std::chrono::milliseconds(1000));
        return static_cast<CharCreateResult>(result.value_or(0xFF));
    };
    TF_CHECK(check("Pena") == CharCreateResult::CHAR_CREATE_NAME_IN_USE);
    TF_CHECK(check("Admin") == CharCreateResult::CHAR_NAME_RESERVED);
    TF_CHECK(check("Aldara") == CharCreateResult::CHAR_CREATE_SUCCESS);
    TF_CHECK_EQ(db_int(tw, "SELECT COUNT(*) FROM characters"), 1);  // checking never reserves

    // Two in the same second: the second is rate limited.
    client.send(Opcode::CMSG_CHAR_NAME_CHECK, [](ByteBuffer& b) { b.write_string("Bran"); });
    client.send(Opcode::CMSG_CHAR_NAME_CHECK, [](ByteBuffer& b) { b.write_string("Bran"); });
    tw.tick();
    TF_CHECK(first_u8(client, Opcode::SMSG_CHAR_NAME_CHECK) == static_cast<std::uint8_t>(CharCreateResult::CHAR_CREATE_SUCCESS));
    TF_CHECK(first_u8(client, Opcode::SMSG_CHAR_NAME_CHECK) ==
             static_cast<std::uint8_t>(CharCreateResult::CHAR_CREATE_RATE_LIMITED));
}

TF_TEST(s02_enum_lists_own_characters_in_creation_order) {
    test::TestWorld tw({"s02_characters"}, kConfig);
    auto client = authenticated(tw);
    auto first = create(tw, client, "Aldara", 1, 1, {1, 4, 2, 5, 3, 2});
    auto second = create(tw, client, "Gorza", 5, 6);
    auto stranger = authenticated(tw, "otra");
    create(tw, stranger, "Ajeno");

    auto list = char_enum(tw, client);
    TF_CHECK(list.has_value());
    if (!list) return;
    TF_CHECK_EQ(list->characters.size(), 2u);
    if (list->characters.size() != 2) return;
    TF_CHECK_EQ(list->characters[0].guid, first.guid);
    TF_CHECK_EQ(list->characters[0].name, std::string("Aldara"));
    TF_CHECK_EQ(list->characters[0].level, 1);
    TF_CHECK_EQ(list->characters[0].zone_id, 1);
    TF_CHECK((list->characters[0].appearance == std::array<std::uint8_t, 6>{1, 4, 2, 5, 3, 2}));
    TF_CHECK_EQ(list->characters[0].at_login, 32u);
    TF_CHECK_EQ(list->characters[0].purge_at, 0u);
    TF_CHECK_EQ(list->characters[1].guid, second.guid);
    TF_CHECK_EQ(list->characters[1].race_id, 5);
    TF_CHECK_EQ(list->characters[1].class_id, 6);
    TF_CHECK_EQ(list->last_guid, 0u);
}

TF_TEST(s02_enum_is_throttled) {
    test::TestWorld tw({"s02_characters"});  // default: one every 2 s
    auto client = authenticated(tw);
    TF_CHECK(char_enum(tw, client).has_value());
    TF_CHECK(!char_enum(tw, client).has_value());
    tw.advance(std::chrono::milliseconds(2000));
    TF_CHECK(char_enum(tw, client).has_value());
}

TF_TEST(s02_delete_soft_and_hard) {
    test::TestWorld tw({"s02_characters"}, kConfig);
    auto client = authenticated(tw);
    auto low = create(tw, client, "Novata");
    auto high = create(tw, client, "Veterana");
    tw.characters_db().exec("UPDATE characters SET level = 10 WHERE guid = " + counter_of(high.guid));
    auto del = [&](std::uint64_t guid, const std::string& word) {
        client.send(Opcode::CMSG_CHAR_DELETE, [&](ByteBuffer& b) {
            b.write_u64(guid);
            b.write_string(word);
        });
        tw.tick();
        auto packet = client.expect(Opcode::SMSG_CHAR_DELETE);
        TF_CHECK(packet.has_value());
        std::pair<CharDeleteResult, std::uint64_t> out{CharDeleteResult::CHAR_DELETE_FAILED, 0};
        if (packet) {
            out.first = static_cast<CharDeleteResult>(packet->payload.read_u8().value_or(0xFF));
            out.second = packet->payload.read_u64().value_or(0);
        }
        return out;
    };

    TF_CHECK(del(low.guid, "borrar").first == CharDeleteResult::CHAR_DELETE_FAILED);  // the word is exact

    // Level 1-4: gone for good, and the name is free again (R20).
    auto hard = del(low.guid, "BORRAR");
    TF_CHECK(hard.first == CharDeleteResult::CHAR_DELETE_SUCCESS);
    TF_CHECK_EQ(hard.second, 0u);
    TF_CHECK_EQ(db_int(tw, "SELECT COUNT(*) FROM characters WHERE guid = " + counter_of(low.guid)), 0);
    TF_CHECK(create(tw, client, "Novata").result == CharCreateResult::CHAR_CREATE_SUCCESS);

    // Level 5+: recoverable for 30 days, still listed with its deadline (R19).
    const auto now = db::unix_now();
    auto soft = del(high.guid, "BORRAR");
    TF_CHECK(soft.first == CharDeleteResult::CHAR_DELETE_SUCCESS);
    TF_CHECK(soft.second >= static_cast<std::uint64_t>(now + 30 * 86400 - 5));
    TF_CHECK(soft.second <= static_cast<std::uint64_t>(now + 30 * 86400 + 5));
    TF_CHECK_EQ(db_int(tw, "SELECT state FROM characters WHERE guid = " + counter_of(high.guid)), 2);
    TF_CHECK(del(high.guid, "BORRAR").first == CharDeleteResult::CHAR_DELETE_FAILED);  // already deleted
    auto other = authenticated(tw, "otra");
    TF_CHECK(create(tw, other, "Veterana").result == CharCreateResult::CHAR_CREATE_NAME_IN_USE);  // name kept
    auto list = char_enum(tw, client);
    TF_CHECK(list.has_value());
    if (list) {
        bool listed = false;
        for (const auto& e : list->characters) listed = listed || (e.guid == high.guid && e.purge_at == soft.second);
        TF_CHECK(listed);
    }
}

TF_TEST(s02_delete_foreign_guid_closes_the_session) {
    test::TestWorld tw({"s02_characters"}, kConfig);
    auto owner = authenticated(tw);
    auto victim = create(tw, owner, "Aldara");
    auto thief = authenticated(tw, "ladron");
    thief.send(Opcode::CMSG_CHAR_DELETE, [&](ByteBuffer& b) {
        b.write_u64(victim.guid);
        b.write_string("BORRAR");
    });
    tw.tick();
    TF_CHECK(thief.session().close_requested());
    TF_CHECK(first_u8(thief, Opcode::SMSG_SESSION_CLOSED) == static_cast<std::uint8_t>(SessionCloseReason::PROTOCOL_ERROR));
    TF_CHECK_EQ(db_int(tw, "SELECT state FROM characters WHERE guid = " + counter_of(victim.guid)), 1);
}

TF_TEST(s02_purge_erases_expired_deleted_characters) {
    test::TestWorld tw({"s02_characters"}, kConfig + "Characters.PurgeIntervalHours = 1\n");
    auto client = authenticated(tw);
    auto expired = create(tw, client, "Caducada");
    auto recent = create(tw, client, "Reciente");
    tw.characters_db().exec("UPDATE characters SET state = 2, purge_at = 1 WHERE guid = " + counter_of(expired.guid));
    tw.characters_db().exec("UPDATE characters SET state = 2, purge_at = 9999999999 WHERE guid = " + counter_of(recent.guid));
    tw.advance(std::chrono::hours(1), std::chrono::minutes(1));
    TF_CHECK_EQ(db_int(tw, "SELECT COUNT(*) FROM characters WHERE guid = " + counter_of(expired.guid)), 0);
    TF_CHECK_EQ(db_int(tw, "SELECT COUNT(*) FROM characters WHERE guid = " + counter_of(recent.guid)), 1);
}

TF_TEST(s02_character_screen_opcodes_need_authentication) {
    test::TestWorld tw({"s02_characters"}, kConfig);
    auto client = tw.connect();
    client.send(Opcode::CMSG_CHAR_ENUM);
    tw.tick();
    TF_CHECK_EQ(client.count(Opcode::SMSG_CHAR_ENUM), 0u);
}
