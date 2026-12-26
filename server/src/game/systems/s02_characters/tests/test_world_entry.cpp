// Entering and leaving the world (docs/sistemas/02-personajes.md, R28-R49),
// and the full flow from the realm ticket to the logout.
#include "game/core/contracts/s02_characters.hpp"
#include "game/core/contracts/s05_combat.hpp"
#include "game/core/contracts/s17_zones.hpp"
#include "game/core/contracts/s22_terrain.hpp"
#include "game/core/game_events.hpp"
#include "game/systems/s02_characters/tests/s02_test_helpers.hpp"
#include "game/world.hpp"

#include <cmath>
#include <filesystem>
#include <fstream>
#include <iterator>

using namespace tf;
using namespace tf::test::s02;

namespace {

class FakeZones final : public IZones {
public:
    bool rest = false;
    const ZoneInfo* zone_at(const Position&) const override { return nullptr; }
    bool is_rest_area(const Position&) const override { return rest; }
    bool pvp_allowed(const Player&, const Player&) const override { return false; }
    bool teleport(Player&, const Position&) override { return false; }
};

class FakeCombat final : public ICombat {
public:
    bool fighting = false;
    std::uint32_t deal_damage(Entity&, Entity&, std::uint32_t, DamageSchool, std::uint32_t, bool, bool) override { return 0; }
    std::uint32_t heal(Entity&, Entity&, std::uint32_t, std::uint32_t) override { return 0; }
    bool in_combat(const Entity&) const override { return fighting; }
    bool can_attack(const Entity&, const Entity&) const override { return false; }
    void add_threat(Entity&, const Entity&, float) override {}
    ObjectGuid top_threat(const Entity&) const override { return {}; }
};

// Water west of x = 40: nothing there is walkable.
class FakeTerrain final : public ITerrain {
public:
    TerrainInfo at(std::uint32_t, float, float) const override { return {}; }
    bool is_walkable(std::uint32_t, float x, float) const override { return x >= 40.0f; }
    std::uint64_t seed(std::uint32_t) const override { return 0; }
};

struct LoggedIn {
    test::FakeClient client;
    std::uint64_t guid;
};

LoggedIn create_and_login(test::TestWorld& tw, const std::string& user = "tester", const std::string& name = "Aldara") {
    auto client = authenticated(tw, user);
    auto reply = create(tw, client, name, 1, 1, {1, 2, 0, 3, 4, 1});
    TF_CHECK(reply.result == CharCreateResult::CHAR_CREATE_SUCCESS);
    login(tw, client, reply.guid);
    return {std::move(client), reply.guid};
}

std::optional<std::array<std::uint8_t, 3>> logout_response(test::FakeClient& client) {
    auto packet = client.expect(Opcode::SMSG_LOGOUT_RESPONSE);
    if (!packet) return std::nullopt;
    std::array<std::uint8_t, 3> out{};
    for (auto& v : out) v = packet->payload.read_u8().value_or(0xFF);
    return out;
}

}  // namespace

TF_TEST(s02_login_enters_the_world) {
    test::TestWorld tw({"s02_characters"}, kConfig);
    std::vector<PlayerEnteredWorld> entered;
    tw.world().events().subscribe<PlayerEnteredWorld>([&](const PlayerEnteredWorld& e) { entered.push_back(e); });
    auto [client, guid] = create_and_login(tw);

    auto verify = client.expect(Opcode::SMSG_LOGIN_VERIFY_WORLD);
    TF_CHECK(verify.has_value());
    if (verify) {
        TF_CHECK_EQ(verify->payload.read_u16().value_or(0), 1);
        TF_CHECK_EQ(verify->payload.read_f32().value_or(0), 32.5f);
        TF_CHECK_EQ(verify->payload.read_f32().value_or(0), 32.5f);
        TF_CHECK_EQ(verify->payload.read_u8().value_or(9), 0);
        TF_CHECK_EQ(verify->payload.remaining(), 0u);
    }
    auto intro = client.expect(Opcode::SMSG_FIRST_LOGIN_INTRO);
    TF_CHECK(intro.has_value());
    if (intro) {
        TF_CHECK_EQ(intro->payload.read_u8().value_or(0), 1);
        TF_CHECK_EQ(intro->payload.read_u32().value_or(0), 1u);
    }
    TF_CHECK(client.session().state() == SessionState::in_world);
    TF_CHECK_EQ(client.session().player_guid(), guid);
    TF_CHECK_EQ(entered.size(), 1u);
    if (!entered.empty()) {
        TF_CHECK_EQ(entered[0].player.raw, guid);
        TF_CHECK(entered[0].first_login);
    }
    Player* player = tw.world().find_player(ObjectGuid{guid});
    TF_CHECK(player != nullptr);
    if (!player) return;
    TF_CHECK_EQ(player->name, std::string("Aldara"));
    TF_CHECK(player->faction == Faction::seal);
    TF_CHECK_EQ(player->gender, 1);
    const auto* appearance = player->get<Appearance>();
    TF_CHECK(appearance != nullptr);
    if (appearance) {
        TF_CHECK_EQ(appearance->skin_tone, 2);
        TF_CHECK_EQ(appearance->hair_color, 4);
        TF_CHECK_EQ(appearance->beard, 1);
    }
    TF_CHECK_EQ(db_int(tw, "SELECT online FROM characters WHERE guid = " + counter_of(guid)), 1);
}

TF_TEST(s02_login_rejects_foreign_unknown_and_repeated) {
    test::TestWorld tw({"s02_characters"}, kConfig);
    auto owner = authenticated(tw);
    auto mine = create(tw, owner, "Aldara");

    auto unknown = authenticated(tw, "otra");
    login(tw, unknown, ObjectGuid::make(GuidType::player, 999).raw);
    TF_CHECK(first_u8(unknown, Opcode::SMSG_CHARACTER_LOGIN_FAILED) ==
             static_cast<std::uint8_t>(CharLoginFailure::LOGIN_NO_CHARACTER));
    TF_CHECK(unknown.session().state() == SessionState::authenticated);

    login(tw, unknown, mine.guid);  // R29: another account's guid
    TF_CHECK(unknown.session().close_requested());
    TF_CHECK(first_u8(unknown, Opcode::SMSG_SESSION_CLOSED) == static_cast<std::uint8_t>(SessionCloseReason::PROTOCOL_ERROR));
    TF_CHECK(tw.world().find_player(ObjectGuid{mine.guid}) == nullptr);

    // Two logins in a row: the second is dropped.
    owner.send(Opcode::CMSG_PLAYER_LOGIN, [&](ByteBuffer& b) { b.write_u64(mine.guid); });
    owner.send(Opcode::CMSG_PLAYER_LOGIN, [&](ByteBuffer& b) { b.write_u64(mine.guid); });
    tw.tick();
    TF_CHECK_EQ(owner.count(Opcode::SMSG_LOGIN_VERIFY_WORLD), 1u);
    TF_CHECK_EQ(owner.count(Opcode::SMSG_CHARACTER_LOGIN_FAILED), 0u);
}

TF_TEST(s02_login_requires_rename_when_flagged) {
    test::TestWorld tw({"s02_characters"}, kConfig);
    auto client = authenticated(tw);
    auto reply = create(tw, client, "Aldara");
    tw.characters_db().exec("UPDATE characters SET at_login = 1 WHERE guid = " + counter_of(reply.guid));
    login(tw, client, reply.guid);
    TF_CHECK(first_u8(client, Opcode::SMSG_CHARACTER_LOGIN_FAILED) ==
             static_cast<std::uint8_t>(CharLoginFailure::LOGIN_RENAME_REQUIRED));
}

TF_TEST(s02_login_one_character_per_account) {
    test::TestWorld tw({"s02_characters"}, kConfig);
    auto [first, guid] = create_and_login(tw);
    tw.world().find_player(ObjectGuid{guid})->position.x = 50.0f;

    auto second = authenticated(tw);  // same account, another connection
    login(tw, second, guid);
    TF_CHECK(first.session().close_requested());
    TF_CHECK(first_u8(first, Opcode::SMSG_SESSION_CLOSED) == static_cast<std::uint8_t>(SessionCloseReason::DUPLICATE_LOGIN));
    TF_CHECK(second.session().state() == SessionState::in_world);
    TF_CHECK_EQ(tw.world().player_count(), 1u);
    Player* player = tw.world().find_player(ObjectGuid{guid});
    TF_CHECK(player && player->session_id == second.session().id());
    TF_CHECK(player && player->position.x == 50.0f);  // loaded after the old session saved
}

TF_TEST(s02_login_moves_off_unwalkable_position) {
    test::TestWorld tw({"s02_characters"}, kConfig);
    tw.world().services().provide<ITerrain>(std::make_shared<FakeTerrain>());
    auto client = authenticated(tw);
    auto reply = create(tw, client, "Aldara");
    tw.characters_db().exec("UPDATE characters SET position_x = 37.5 WHERE guid = " + counter_of(reply.guid));
    login(tw, client, reply.guid);
    Player* player = tw.world().find_player(ObjectGuid{reply.guid});
    TF_CHECK(player != nullptr);
    if (player) TF_CHECK_EQ(player->position.x, 40.5f);  // nearest walkable, 3 tiles east
}

// R32b: the world was made again. The young wake up where their race begins and
// the rest in their capital, once; what they own is still theirs.
TF_TEST(s02_new_world_brings_everyone_home_once) {
    test::TestWorld tw({"s02_characters", "s22_worldgen"}, kConfig);
    const auto& terrain = *tw.world().services().get<ITerrain>();
    auto client = authenticated(tw);
    const auto young = create(tw, client, "Aldara", 1);
    const auto old = create(tw, client, "Brunilda", 2);
    auto& db = tw.characters_db();
    db.exec("UPDATE characters SET position_x = 584.5, position_y = 2088.5");
    db.exec("INSERT OR REPLACE INTO character_money (character_guid, money) VALUES (" + counter_of(old.guid) + ", 77)");
    db.exec("UPDATE characters SET level = 30 WHERE guid = " + counter_of(old.guid));
    db.exec("INSERT INTO character_homebind (guid, bound, position_x) VALUES (" + counter_of(old.guid) + ", 1, 9)");
    db.exec("INSERT INTO character_place (guid, poi_id, discovered_at) VALUES (" + counter_of(old.guid) + ", 3, 1)");
    db.exec("INSERT INTO character_death (guid, death_state, corpse_x) VALUES (" + counter_of(old.guid) + ", 2, 9)");

    std::ifstream file(std::filesystem::path(TF_SQL_DIR) / "characters" / "90_001_new_world.sql");
    db.exec(std::string(std::istreambuf_iterator<char>(file), {}));
    TF_CHECK_EQ(db_int(tw, "SELECT COUNT(*) FROM character_homebind"), 0);
    TF_CHECK_EQ(db_int(tw, "SELECT COUNT(*) FROM character_place"), 0);
    TF_CHECK_EQ(db_int(tw, "SELECT death_state FROM character_death"), 0);
    TF_CHECK_EQ(db_int(tw, "SELECT MAX(money) FROM character_money"), 77);

    auto lands_on = [&](std::uint64_t guid, const char* place) {
        login(tw, client, guid);
        const Player* player = tw.world().find_player(ObjectGuid{guid});
        const auto plaza = terrain.mark(place, "plaza");
        TF_CHECK(player && plaza);
        if (!player || !plaza) return;
        TF_CHECK(player->position.x == plaza->x && player->position.y == plaza->y);
        TF_CHECK(terrain.is_walkable(0, player->position.x, player->position.y));
    };
    lands_on(young.guid, "start_human");
    // Next time it stays where it was left.
    tw.world().find_player(ObjectGuid{young.guid})->position.x += 1.0f;
    const float x = tw.world().find_player(ObjectGuid{young.guid})->position.x;
    client.send(Opcode::CMSG_LOGOUT_REQUEST);
    tw.advance(std::chrono::seconds(21));
    lands_on(old.guid, "city_dwarf");
    client.send(Opcode::CMSG_LOGOUT_REQUEST);
    tw.advance(std::chrono::seconds(21));
    login(tw, client, young.guid);
    const Player* again = tw.world().find_player(ObjectGuid{young.guid});
    TF_CHECK(again && again->position.x == x);
}

TF_TEST(s02_logout_timed_returns_to_character_screen) {
    test::TestWorld tw({"s02_characters"}, kConfig);
    std::vector<PlayerLeavingWorld> leaving;
    tw.world().events().subscribe<PlayerLeavingWorld>([&](const PlayerLeavingWorld& e) { leaving.push_back(e); });
    auto [client, guid] = create_and_login(tw);
    client.take_received();
    tw.world().find_player(ObjectGuid{guid})->position.x = 45.25f;

    client.send(Opcode::CMSG_LOGOUT_REQUEST);
    tw.tick();
    auto response = logout_response(client);
    TF_CHECK((response == std::array<std::uint8_t, 3>{0, 0, 20}));
    auto* characters = tw.world().services().get<ICharacters>();
    TF_CHECK(characters && characters->is_logging_out(*tw.world().find_player(ObjectGuid{guid})));

    tw.advance(std::chrono::seconds(19));
    TF_CHECK_EQ(client.count(Opcode::SMSG_LOGOUT_COMPLETE), 0u);
    tw.advance(std::chrono::seconds(2));
    TF_CHECK_EQ(client.count(Opcode::SMSG_LOGOUT_COMPLETE), 1u);
    TF_CHECK(client.session().state() == SessionState::authenticated);
    TF_CHECK(!client.session().close_requested());  // back to the selection, same connection
    TF_CHECK(tw.world().find_player(ObjectGuid{guid}) == nullptr);
    TF_CHECK_EQ(leaving.size(), 1u);
    const auto where = " FROM characters WHERE guid = " + counter_of(guid);
    TF_CHECK_EQ(db_double(tw, "SELECT position_x" + where), 45.25);
    TF_CHECK_EQ(db_int(tw, "SELECT online" + where), 0);
    TF_CHECK_EQ(db_int(tw, "SELECT at_login" + where), 0);  // first login flag cleared

    // Second time: no intro, and the list preselects it.
    auto list = char_enum(tw, client);
    TF_CHECK(list && list->last_guid == guid);
    login(tw, client, guid);
    TF_CHECK_EQ(client.count(Opcode::SMSG_LOGIN_VERIFY_WORLD), 1u);
    TF_CHECK_EQ(client.count(Opcode::SMSG_FIRST_LOGIN_INTRO), 0u);
}

TF_TEST(s02_logout_instant_in_rest_area) {
    test::TestWorld tw({"s02_characters"}, kConfig);
    auto zones = std::make_shared<FakeZones>();
    zones->rest = true;
    tw.world().services().provide<IZones>(zones);
    auto [client, guid] = create_and_login(tw);
    client.send(Opcode::CMSG_LOGOUT_REQUEST);
    tw.tick();
    TF_CHECK((logout_response(client) == std::array<std::uint8_t, 3>{0, 1, 0}));
    TF_CHECK_EQ(client.count(Opcode::SMSG_LOGOUT_COMPLETE), 1u);
    TF_CHECK(tw.world().find_player(ObjectGuid{guid}) == nullptr);
    TF_CHECK_EQ(db_int(tw, "SELECT is_logout_resting FROM characters WHERE guid = " + counter_of(guid)), 1);
}

TF_TEST(s02_logout_refused_in_combat) {
    test::TestWorld tw({"s02_characters"}, kConfig);
    auto combat = std::make_shared<FakeCombat>();
    combat->fighting = true;
    tw.world().services().provide<ICombat>(combat);
    auto [client, guid] = create_and_login(tw);
    client.send(Opcode::CMSG_LOGOUT_REQUEST);
    tw.tick();
    TF_CHECK((logout_response(client) == std::array<std::uint8_t, 3>{1, 0, 0}));
    tw.advance(std::chrono::seconds(25));
    TF_CHECK(tw.world().find_player(ObjectGuid{guid}) != nullptr);
}

TF_TEST(s02_logout_cancelled_by_request_or_combat) {
    test::TestWorld tw({"s02_characters"}, kConfig);
    auto [client, guid] = create_and_login(tw);
    client.send(Opcode::CMSG_LOGOUT_REQUEST);
    tw.tick();
    client.send(Opcode::CMSG_LOGOUT_CANCEL);
    tw.tick();
    TF_CHECK(first_u8(client, Opcode::SMSG_LOGOUT_CANCEL_ACK) == static_cast<std::uint8_t>(LogoutCancelReason::REQUESTED));
    tw.advance(std::chrono::seconds(25));
    TF_CHECK_EQ(client.count(Opcode::SMSG_LOGOUT_COMPLETE), 0u);

    client.send(Opcode::CMSG_LOGOUT_REQUEST);
    tw.tick();
    tw.world().events().publish(EnteredCombat{ObjectGuid{guid}});  // R39
    TF_CHECK(first_u8(client, Opcode::SMSG_LOGOUT_CANCEL_ACK) == static_cast<std::uint8_t>(LogoutCancelReason::COMBAT));
    tw.advance(std::chrono::seconds(25));
    TF_CHECK(tw.world().find_player(ObjectGuid{guid}) != nullptr);
}

TF_TEST(s02_disconnect_saves_and_removes) {
    test::TestWorld tw({"s02_characters"}, kConfig);
    std::vector<PlayerLeavingWorld> leaving;
    tw.world().events().subscribe<PlayerLeavingWorld>([&](const PlayerLeavingWorld& e) { leaving.push_back(e); });
    auto [client, guid] = create_and_login(tw);
    tw.world().find_player(ObjectGuid{guid})->position.y = 60.0f;
    tw.world().remove_session(client.session().id());
    TF_CHECK(tw.world().find_player(ObjectGuid{guid}) == nullptr);
    TF_CHECK_EQ(leaving.size(), 1u);
    TF_CHECK_EQ(db_double(tw, "SELECT position_y FROM characters WHERE guid = " + counter_of(guid)), 60.0);
    TF_CHECK_EQ(db_int(tw, "SELECT online FROM characters WHERE guid = " + counter_of(guid)), 0);
}

TF_TEST(s02_periodic_save) {
    test::TestWorld tw({"s02_characters"}, kConfig + "Characters.SaveIntervalSeconds = 10\n");
    auto [client, guid] = create_and_login(tw);
    tw.world().find_player(ObjectGuid{guid})->position.x = 70.0f;
    tw.advance(std::chrono::seconds(21));
    TF_CHECK_EQ(db_double(tw, "SELECT position_x FROM characters WHERE guid = " + counter_of(guid)), 70.0);
    TF_CHECK(db_int(tw, "SELECT save_revision FROM characters WHERE guid = " + counter_of(guid)) >= 1);
}

// The whole trip of the task: realm ticket -> list -> create -> login -> logout.
TF_TEST(s02_full_flow) {
    test::TestWorld tw({"s02_characters"});
    auto client = authenticated(tw, "aldara");

    auto empty = char_enum(tw, client);
    TF_CHECK(empty && empty->characters.empty());

    auto created = create(tw, client, "Gorza", 5, 6);  // orc shaman, Velo
    TF_CHECK(created.result == CharCreateResult::CHAR_CREATE_SUCCESS);

    tw.advance(std::chrono::seconds(2));  // the list is throttled to one every 2 s
    auto list = char_enum(tw, client);
    TF_CHECK(list && list->characters.size() == 1 && list->characters[0].guid == created.guid);

    login(tw, client, created.guid);
    auto verify = client.expect(Opcode::SMSG_LOGIN_VERIFY_WORLD);
    TF_CHECK(verify.has_value());
    if (verify) TF_CHECK_EQ(verify->payload.read_u16().value_or(0), 2);  // the Velo's provisional map
    TF_CHECK(client.session().state() == SessionState::in_world);
    TF_CHECK(tw.world().find_player(ObjectGuid{created.guid}) != nullptr);

    client.send(Opcode::CMSG_LOGOUT_REQUEST);
    tw.tick();
    TF_CHECK((logout_response(client) == std::array<std::uint8_t, 3>{0, 0, 20}));
    tw.advance(std::chrono::seconds(21));
    TF_CHECK_EQ(client.count(Opcode::SMSG_LOGOUT_COMPLETE), 1u);
    TF_CHECK(client.session().state() == SessionState::authenticated);
    TF_CHECK_EQ(tw.world().player_count(), 0u);
}

// R42: in combat the character stays 20 s after the connection is cut.
TF_TEST(s02_disconnect_in_combat_stays_twenty_seconds) {
    test::TestWorld tw({"s02_characters"}, kConfig);
    auto combat = std::make_shared<FakeCombat>();
    tw.world().services().provide<ICombat>(combat);
    std::size_t leaving = 0;
    tw.world().events().subscribe<PlayerLeavingWorld>([&](const PlayerLeavingWorld&) { ++leaving; });
    auto [client, guid] = create_and_login(tw);
    combat->fighting = true;
    tw.world().remove_session(client.session().id());
    tw.advance(std::chrono::seconds(19));
    Player* body = tw.world().find_player(ObjectGuid{guid});
    TF_CHECK(body != nullptr);
    TF_CHECK_EQ(leaving, 0u);
    if (!body) return;
    body->position.y = 61.0f;  // what happens to it meanwhile is saved
    tw.advance(std::chrono::seconds(2));
    TF_CHECK(tw.world().find_player(ObjectGuid{guid}) == nullptr);
    TF_CHECK_EQ(leaving, 1u);
    TF_CHECK_EQ(db_double(tw, "SELECT position_y FROM characters WHERE guid = " + counter_of(guid)), 61.0);
    TF_CHECK_EQ(db_int(tw, "SELECT online FROM characters WHERE guid = " + counter_of(guid)), 0);
}

TF_TEST(s02_reconnect_in_time_gets_the_same_body_back) {
    for (const bool cut : {true, false}) {  // the old connection is gone, or still there
        test::TestWorld tw({"s02_characters"}, kConfig);
        auto combat = std::make_shared<FakeCombat>();
        tw.world().services().provide<ICombat>(combat);
        std::size_t leaving = 0, entered = 0;
        tw.world().events().subscribe<PlayerLeavingWorld>([&](const PlayerLeavingWorld&) { ++leaving; });
        tw.world().events().subscribe<PlayerEnteredWorld>([&](const PlayerEnteredWorld& e) { entered += e.same_body ? 1 : 0; });
        auto [first, guid] = create_and_login(tw);
        Player* body = tw.world().find_player(ObjectGuid{guid});
        combat->fighting = true;
        const auto old_session = first.session().id();
        if (cut) tw.world().remove_session(old_session);
        tw.advance(std::chrono::seconds(5));

        auto second = authenticated(tw);
        login(tw, second, guid);
        TF_CHECK(tw.world().find_player(ObjectGuid{guid}) == body);
        TF_CHECK_EQ(tw.world().player_count(), 1u);
        TF_CHECK_EQ(leaving, 0u);
        TF_CHECK_EQ(entered, 1u);
        TF_CHECK_EQ(second.count(Opcode::SMSG_LOGIN_VERIFY_WORLD), 1u);
        TF_CHECK(second.session().state() == SessionState::in_world);
        TF_CHECK(tw.world().player_of(second.session()) == body);
        if (!cut) {
            TF_CHECK(tw.world().player_of(first.session()) == nullptr);  // it no longer plays it
            tw.world().remove_session(old_session);
        }
        tw.advance(std::chrono::seconds(30));
        TF_CHECK(tw.world().find_player(ObjectGuid{guid}) == body);
        TF_CHECK_EQ(leaving, 0u);
        // Out of combat, a cut is what it was: gone at once and saved.
        combat->fighting = false;
        tw.world().remove_session(second.session().id());
        TF_CHECK(tw.world().find_player(ObjectGuid{guid}) == nullptr);
        TF_CHECK_EQ(leaving, 1u);
    }
}

// Nor is another character of the account a way out of a fight.
TF_TEST(s02_other_character_waits_until_the_one_in_combat_is_out) {
    test::TestWorld tw({"s02_characters"}, kConfig);
    auto combat = std::make_shared<FakeCombat>();
    tw.world().services().provide<ICombat>(combat);
    auto setup = authenticated(tw);
    const auto other = create(tw, setup, "Brunilda").guid;
    const auto fighter = create(tw, setup, "Aldara").guid;
    login(tw, setup, fighter);
    combat->fighting = true;
    auto second = authenticated(tw);  // without cutting the first one
    login(tw, second, other);
    TF_CHECK(first_u8(second, Opcode::SMSG_CHARACTER_LOGIN_FAILED) == static_cast<std::uint8_t>(CharLoginFailure::LOGIN_ERROR));
    TF_CHECK(tw.world().find_player(ObjectGuid{fighter}) != nullptr);
    TF_CHECK(tw.world().find_player(ObjectGuid{other}) == nullptr);
    tw.world().remove_session(setup.session().id());
    tw.advance(std::chrono::seconds(21));
    TF_CHECK(tw.world().find_player(ObjectGuid{fighter}) == nullptr);
    login(tw, second, other);
    TF_CHECK(tw.world().find_player(ObjectGuid{other}) != nullptr);
}
