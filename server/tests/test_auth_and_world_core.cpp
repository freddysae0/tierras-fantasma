// The login flow of docs/sistemas/23-protocolo-de-red.md:
//   unit level  -> AuthService handlers without HTTP; ticket checks with FakeClient
//   wire level  -> real HTTP authserver + real ENet worldserver + MockClient
#include "auth/auth_server.hpp"
#include "auth/auth_service.hpp"
#include "common/crypto.hpp"
#include "common/db/migrations.hpp"
#include "common/net/enet_transport.hpp"
#include "tests/support/mock_client.hpp"
#include "tests/support/test_world.hpp"
#include "tests/tf_test.hpp"

#include <filesystem>

using namespace tf;
using nlohmann::json;

namespace {

std::unique_ptr<db::Database> auth_db_at(const std::string& path) {
    auto db = db::Database::open(path);
    auto result = db::apply_migrations(*db, std::filesystem::path(TF_SQL_DIR) / "auth");
    if (!result.ok()) throw std::runtime_error(result.error);
    return db;
}

// Copies the field: TF_CHECK_EQ keeps references, and a reference into a
// temporary Reply would dangle.
std::string result_of(const auth::AuthService::Reply& reply) { return reply.body.value("result", std::string()); }
std::string result_of(const json& body) { return body.value("result", std::string()); }

AuthResult auth_result(const Packet& packet) {
    ByteBuffer copy(std::span(packet.payload.data()));
    return static_cast<AuthResult>(copy.read_u8().value_or(0xFF));
}

void write_auth_session(ByteBuffer& b, const std::string& ticket_hex, std::uint32_t version = 1) {
    b.write_bytes(crypto::from_hex(ticket_hex).value_or(crypto::Bytes{}));
    b.write_u32(version);
}

}  // namespace

TF_TEST(auth_register_logon_ticket_flow) {
    auto db = auth_db_at(":memory:");
    db->exec("INSERT INTO realmlist (id, name, address, port, online) VALUES (1, 'Brumaria', '127.0.0.1', 7401, 1)");
    auth::AuthService service(std::move(db), {});

    // 01 R4: registering needs the age declaration and the current versions.
    auto reg = [](const char* user, const char* pass) {
        return json{{"username", user}, {"password", pass}, {"client_version", 1},
                    {"age_confirmed", true}, {"privacy_version", "1"}, {"rules_version", "1"}};
    };
    TF_CHECK_EQ(result_of(service.register_account(reg("aldara", "secreto123"))), std::string("REGISTER_OK"));
    TF_CHECK_EQ(result_of(service.register_account(reg("ALDARA", "secreto123"))), std::string("REGISTER_USERNAME_TAKEN"));
    TF_CHECK_EQ(result_of(service.register_account(reg("x", "secreto123"))), std::string("REGISTER_INVALID_USERNAME"));
    TF_CHECK_EQ(result_of(service.register_account(reg("bran", "corta"))), std::string("REGISTER_WEAK_PASSWORD"));

    auto bad = service.logon({{"username", "aldara"}, {"password", "mal"}, {"client_version", 1}});
    auto unknown = service.logon({{"username", "nadie"}, {"password", "mal"}, {"client_version", 1}});
    TF_CHECK_EQ(bad.body["result"], "LOGON_INVALID_CREDENTIALS");
    TF_CHECK_EQ(unknown.body, bad.body);  // same answer: no account enumeration
    TF_CHECK_EQ(result_of(service.logon({{"username", "aldara"}, {"password", "secreto123"}, {"client_version", 9}})), std::string("LOGON_VERSION_INVALID"));

    auto ok = service.logon({{"username", "aldara"}, {"password", "secreto123"}, {"client_version", 1}});
    TF_CHECK_EQ(ok.body["result"], "LOGON_OK");
    const std::string token = ok.body["session_token"];

    const int status = service.realms("wrong-token").status;
    TF_CHECK_EQ(status, 401);
    auto realms = service.realms(token);
    TF_CHECK_EQ(realms.body["realms"].size(), 1u);
    TF_CHECK_EQ(realms.body["realms"][0]["name"], "Brumaria");

    auto ticket = service.realm_ticket(token, {{"realm_id", 1}});
    TF_CHECK_EQ(ticket.body["result"], "TICKET_OK");
    TF_CHECK_EQ(ticket.body["ticket"].get<std::string>().size(), 64u);
    TF_CHECK_EQ(result_of(service.realm_ticket(token, {{"realm_id", 99}})), std::string("TICKET_UNKNOWN_REALM"));
}

TF_TEST(world_accepts_a_valid_ticket_once) {
    test::TestWorld tw;
    const auto ticket = tw.make_ticket("aldara");

    auto first = tw.connect();
    first.send(Opcode::CMSG_AUTH_SESSION, [&](ByteBuffer& b) { write_auth_session(b, ticket); });
    tw.tick();
    auto reply = first.expect(Opcode::SMSG_AUTH_RESPONSE);
    TF_CHECK(reply.has_value());
    if (reply) TF_CHECK(auth_result(*reply) == AuthResult::AUTH_OK);
    TF_CHECK(first.session().state() == SessionState::authenticated);
    TF_CHECK(first.session().account_id() != 0u);

    auto second = tw.connect();  // same ticket again: rejected and closed
    second.send(Opcode::CMSG_AUTH_SESSION, [&](ByteBuffer& b) { write_auth_session(b, ticket); });
    tw.tick();
    auto rejected = second.expect(Opcode::SMSG_AUTH_RESPONSE);
    TF_CHECK(rejected.has_value());
    if (rejected) TF_CHECK(auth_result(*rejected) == AuthResult::AUTH_INVALID_TICKET);
    TF_CHECK(second.session().close_requested());
    TF_CHECK(second.session().state() == SessionState::unauthenticated);
}

TF_TEST(world_rejects_wrong_version_and_garbage_tickets) {
    test::TestWorld tw;
    auto client = tw.connect();
    client.send(Opcode::CMSG_AUTH_SESSION, [&](ByteBuffer& b) { write_auth_session(b, tw.make_ticket(), 99); });
    tw.tick();
    auto reply = client.expect(Opcode::SMSG_AUTH_RESPONSE);
    TF_CHECK(reply && auth_result(*reply) == AuthResult::AUTH_VERSION_INVALID);

    auto other = tw.connect();
    other.send(Opcode::CMSG_AUTH_SESSION, [&](ByteBuffer& b) { write_auth_session(b, "abcd"); });  // too short
    tw.tick();
    auto garbage = other.expect(Opcode::SMSG_AUTH_RESPONSE);
    TF_CHECK(garbage && auth_result(*garbage) == AuthResult::AUTH_INVALID_TICKET);
}

TF_TEST(world_drops_in_world_opcodes_before_authentication) {
    test::TestWorld tw;
    auto client = tw.connect();
    client.send(Opcode::CMSG_PING, [](ByteBuffer& b) { b.write_u32(5); });
    client.send(Opcode::CMSG_LOGOUT_REQUEST);  // needs in_world: dropped
    tw.tick();
    TF_CHECK_EQ(client.count(Opcode::SMSG_PONG), 1u);
    TF_CHECK_EQ(client.count(Opcode::SMSG_LOGOUT_COMPLETE), 0u);
}

// The whole path a real client takes, over real sockets.
TF_TEST(e2e_register_logon_ticket_and_enter_world_over_http_and_enet) {
    const auto dir = std::filesystem::temp_directory_path() / "tf_tests" / ("e2e-" + crypto::to_hex(crypto::random_bytes(6)));  // unique per run: several test runs may share the machine
    std::filesystem::remove_all(dir);
    std::filesystem::create_directories(dir);
    const auto auth_path = (dir / "auth.db").string();

    // World side: ENet on a free port, auth DB shared through the same file.
    net::EnetServer network;
    TF_CHECK(network.start("127.0.0.1", 0, 16));
    auto world_auth = auth_db_at(auth_path);
    world_auth->prepare("INSERT INTO realmlist (id, name, address, port, online) VALUES (1, 'Brumaria', '127.0.0.1', ?1, 1)")
        .bind(1, static_cast<int>(network.port()))
        .run();
    db::DbWorker auth_worker(std::move(world_auth), db::DbWorker::Mode::threaded);
    auto chars = db::Database::open(":memory:");
    db::apply_migrations(*chars, std::filesystem::path(TF_SQL_DIR) / "characters");
    db::DbWorker chars_worker(std::move(chars), db::DbWorker::Mode::synchronous);
    Config config;
    ContentStore content(TF_DATA_DIR);
    World world({}, {&config, &auth_worker, &chars_worker, &content, &network});
    auto pump = [&] { world.update(std::chrono::milliseconds(5)); };

    // Auth side: plain HTTP on loopback (TLS is configuration, same code).
    auth::AuthService service(auth_db_at(auth_path), {});
    auth::AuthServer http(service);
    TF_CHECK(http.start({"127.0.0.1", 0, "", "", true}));

    test::MockClient client("http://127.0.0.1:" + std::to_string(http.port()));
    TF_CHECK_EQ(result_of(client.register_account("aldara", "secreto123")), std::string("REGISTER_OK"));
    TF_CHECK_EQ(result_of(client.logon("aldara", "secreto123")), std::string("LOGON_OK"));
    const auto realm_list = client.realms();
    TF_CHECK_EQ(realm_list["realms"].size(), 1u);
    auto ticket = client.request_ticket(1);
    TF_CHECK(ticket.has_value());
    if (!ticket) return;

    TF_CHECK(client.connect_world(ticket->address, ticket->port, pump));
    client.auth_session(ticket->ticket);
    auto reply = client.wait_for(Opcode::SMSG_AUTH_RESPONSE, pump);
    TF_CHECK(reply.has_value());
    if (reply) TF_CHECK(auth_result(*reply) == AuthResult::AUTH_OK);

    client.send(Opcode::CMSG_PING, [](ByteBuffer& b) { b.write_u32(77); });
    auto pong = client.wait_for(Opcode::SMSG_PONG, pump);
    TF_CHECK(pong.has_value());
    if (pong) {
        ByteBuffer copy(std::span(pong->payload.data()));
        TF_CHECK_EQ(copy.read_u32().value_or(0), 77u);
    }
    http.stop();
}
