// System 23 over the real wire: ENet + World + MockClient, and the HTTPS
// authserver with a real TLS certificate (docs/sistemas/23-protocolo-de-red.md).
#include "auth/auth_server.hpp"
#include "auth/auth_service.hpp"
#include "common/crypto.hpp"
#include "common/db/migrations.hpp"
#include "common/metrics.hpp"
#include "common/net/dev_cert.hpp"
#include "common/net/enet_transport.hpp"
#include "game/systems_registry.hpp"
#include "game/world.hpp"
#include "tests/support/mock_client.hpp"
#include "tests/support/temp_dir.hpp"
#include "tests/tf_test.hpp"

#include <filesystem>
#include <memory>

using namespace tf;

namespace {

std::unique_ptr<db::Database> auth_db_at(const std::string& path) {
    auto db = db::Database::open(path);
    auto result = db::apply_migrations(*db, std::filesystem::path(TF_SQL_DIR) / "auth");
    if (!result.ok()) throw std::runtime_error(result.error);
    return db;
}

// A world with real ENet and only system 23 installed. Tickets are written
// straight into its auth database (the authserver is not needed here).
struct WireWorld {
    net::EnetServer network;
    Config config;
    std::unique_ptr<db::DbWorker> auth;
    std::unique_ptr<db::DbWorker> characters;
    std::unique_ptr<ContentStore> content;
    std::unique_ptr<World> world;

    explicit WireWorld(const std::string& config_text = "") {
        config.parse("Log.Level = error\n" + config_text);
        TF_CHECK(network.start("127.0.0.1", 0, 8));
        auto auth_db = auth_db_at(":memory:");
        auth_db->exec("INSERT INTO realmlist (id, name, address, port, online) VALUES (1, 'Pruebas', '127.0.0.1', 1, 1)");
        auth = std::make_unique<db::DbWorker>(std::move(auth_db), db::DbWorker::Mode::synchronous);
        auto chars = db::Database::open(":memory:");
        db::apply_migrations(*chars, std::filesystem::path(TF_SQL_DIR) / "characters");
        characters = std::make_unique<db::DbWorker>(std::move(chars), db::DbWorker::Mode::synchronous);
        content = std::make_unique<ContentStore>(TF_DATA_DIR);
        world = std::make_unique<World>(WorldSettings{}, WorldDeps{&config, auth.get(), characters.get(), content.get(), &network});
        std::vector<std::unique_ptr<System>> chosen;
        for (auto& system : make_all_systems()) {
            if (system->name() == "s23_network") chosen.push_back(std::move(system));
        }
        TF_CHECK(world->install_systems(std::move(chosen)));
    }

    std::string make_ticket() {
        auto& db = auth->startup_connection();
        db.prepare("INSERT OR IGNORE INTO account (username, password_hash, created_at) VALUES ('wire', 'x', ?1)")
            .bind(1, db::unix_now())
            .run();
        const std::string ticket = crypto::to_hex(crypto::random_bytes(32));
        db.prepare(
              "INSERT INTO realm_ticket (ticket_hash, account_id, realm_id, created_at, expires_at)"
              " SELECT ?1, id, 1, ?2, ?3 FROM account WHERE username = 'wire'")
            .bind(1, crypto::to_hex(crypto::sha256(ticket)))
            .bind(2, db::unix_now())
            .bind(3, db::unix_now() + 60)
            .run();
        return ticket;
    }

    test::MockClient::Pump pump() {
        return [this] { world->update(std::chrono::milliseconds(5)); };
    }
};

std::optional<SessionCloseReason> reason_of(const std::optional<Packet>& packet) {
    if (!packet) return std::nullopt;
    ByteBuffer copy(std::span(packet->payload.data()));
    return static_cast<SessionCloseReason>(copy.read_u8().value_or(0xFF));
}

AuthResult auth_result(const Packet& packet) {
    ByteBuffer copy(std::span(packet.payload.data()));
    return static_cast<AuthResult>(copy.read_u8().value_or(0xFF));
}

}  // namespace

TF_TEST(net_wire_garbage_frame_gets_session_closed_protocol_error) {
    WireWorld w;
    test::MockClient client("http://127.0.0.1:1");
    TF_CHECK(client.connect_world("127.0.0.1", w.network.port(), w.pump()));
    client.send_raw({0x01, 0x00, 0x09, 0x00, 0xAA});  // says 9 bytes of payload, carries 1
    auto closed = client.wait_for(Opcode::SMSG_SESSION_CLOSED, w.pump());
    TF_CHECK(reason_of(closed) == SessionCloseReason::PROTOCOL_ERROR);
}

TF_TEST(net_wire_metrics_count_packets_and_bytes_per_opcode) {
    WireWorld w;
    test::MockClient client("http://127.0.0.1:1");
    const auto opened = metrics().counter("net.connections.opened");
    const auto rx_packets = metrics().counter("net.rx.packets.CMSG_PING");
    const auto rx_bytes = metrics().counter("net.rx.bytes.CMSG_PING");
    const auto tx_packets = metrics().counter("net.tx.packets.SMSG_PONG");
    const auto tx_bytes = metrics().counter("net.tx.bytes.SMSG_PONG");
    TF_CHECK(client.connect_world("127.0.0.1", w.network.port(), w.pump()));
    for (std::uint32_t i = 0; i < 3; ++i) {
        client.send(Opcode::CMSG_PING, [&](ByteBuffer& b) { b.write_u32(i); });
        TF_CHECK(client.wait_for(Opcode::SMSG_PONG, w.pump()).has_value());
    }
    // Other tests may run in between only sequentially: the deltas are ours.
    TF_CHECK(metrics().counter("net.connections.opened") - opened >= 1u);
    TF_CHECK_EQ(metrics().counter("net.rx.packets.CMSG_PING") - rx_packets, 3u);
    TF_CHECK_EQ(metrics().counter("net.rx.bytes.CMSG_PING") - rx_bytes, 24u);  // 3 x (4 header + 4 payload)
    TF_CHECK_EQ(metrics().counter("net.tx.packets.SMSG_PONG") - tx_packets, 3u);
    TF_CHECK_EQ(metrics().counter("net.tx.bytes.SMSG_PONG") - tx_bytes, 24u);
}

TF_TEST(net_wire_encrypted_session_end_to_end) {
    WireWorld w("World.EncryptPackets = 1\n");
    const auto ticket = w.make_ticket();
    test::MockClient client("http://127.0.0.1:1");
    TF_CHECK(client.connect_world("127.0.0.1", w.network.port(), w.pump()));
    TF_CHECK(client.start_encryption(ticket, w.pump()));

    client.auth_session(ticket);  // sealed: the ticket never travels in clear
    auto reply = client.wait_for(Opcode::SMSG_AUTH_RESPONSE, w.pump());
    TF_CHECK(reply.has_value());
    if (reply) TF_CHECK(auth_result(*reply) == AuthResult::AUTH_OK);

    for (std::uint32_t i = 0; i < 3; ++i) {  // both directions keep working
        client.send(Opcode::CMSG_PING, [&](ByteBuffer& b) { b.write_u32(100 + i); });
        auto pong = client.wait_for(Opcode::SMSG_PONG, w.pump());
        TF_CHECK(pong.has_value());
    }
}

TF_TEST(net_wire_encrypted_rejects_a_plain_packet_after_start) {
    WireWorld w("World.EncryptPackets = 1\n");
    const auto ticket = w.make_ticket();
    test::MockClient client("http://127.0.0.1:1");
    TF_CHECK(client.connect_world("127.0.0.1", w.network.port(), w.pump()));
    TF_CHECK(client.start_encryption(ticket, w.pump()));
    // A plain frame on an encrypted connection does not authenticate: closed.
    client.send_raw(net::frame(Packet{Opcode::CMSG_PING, {}}));
    auto closed = client.wait_for(Opcode::SMSG_SESSION_CLOSED, w.pump());
    TF_CHECK(reason_of(closed) == SessionCloseReason::PROTOCOL_ERROR);
}

TF_TEST(net_wire_encryption_with_unknown_ticket_is_refused_in_clear) {
    WireWorld w("World.EncryptPackets = 1\n");
    test::MockClient client("http://127.0.0.1:1");
    TF_CHECK(client.connect_world("127.0.0.1", w.network.port(), w.pump()));
    TF_CHECK(!client.start_encryption(crypto::to_hex(crypto::random_bytes(32)), w.pump(), std::chrono::milliseconds(500)));
}

TF_TEST(net_authserver_over_real_tls) {
    const auto dir = test::temp_dir("net_tls");
    const auto pair = net::make_dev_certificate(1);
    TF_CHECK(pair.certificate.find("BEGIN CERTIFICATE") != std::string::npos);
    TF_CHECK(pair.private_key.find("PRIVATE KEY") != std::string::npos);
    TF_CHECK(net::write_pem_pair(pair, dir / "cert.pem", dir / "key.pem"));

    auto db = auth_db_at((dir / "auth.db").string());
    db->exec("INSERT INTO realmlist (id, name, address, port, online) VALUES (1, 'Brumaria', '127.0.0.1', 7401, 1)");
    auth::AuthService service(std::move(db), {});
    auth::AuthServer https(service);
    auth::ListenSettings listen;
    listen.bind_address = "127.0.0.1";
    listen.port = 0;
    listen.tls_cert_file = (dir / "cert.pem").string();
    listen.tls_key_file = (dir / "key.pem").string();
    TF_CHECK(https.start(listen));
    TF_CHECK(https.tls());

    test::MockClient client("https://127.0.0.1:" + std::to_string(https.port()), /*verify_tls=*/false);
    TF_CHECK_EQ(client.register_account("aldara", "secreto123").value("result", std::string()), std::string("REGISTER_OK"));
    TF_CHECK_EQ(client.logon("aldara", "secreto123").value("result", std::string()), std::string("LOGON_OK"));
    TF_CHECK_EQ(client.realms()["realms"].size(), 1u);
    TF_CHECK_EQ(client.last_status(), 200);

    // Plain HTTP against the TLS port gets nothing useful.
    test::MockClient plain("http://127.0.0.1:" + std::to_string(https.port()));
    plain.logon("aldara", "secreto123");
    TF_CHECK(plain.last_status() != 200);
    https.stop();
}
