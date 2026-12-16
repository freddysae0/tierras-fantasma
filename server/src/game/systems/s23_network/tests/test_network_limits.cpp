// System 23 · limits per session, idle timeouts and SMSG_SESSION_CLOSED
// (docs/sistemas/23-protocolo-de-red.md R18-R24), in process with FakeClient.
#include "common/crypto.hpp"
#include "common/metrics.hpp"
#include "game/systems/s23_network/network_guard.hpp"
#include "game/systems/s23_network/opcode_limits.hpp"
#include "tests/support/test_world.hpp"
#include "tests/tf_test.hpp"

#include <memory>
#include <vector>

using namespace tf;
using nlohmann::json;

namespace {

std::optional<SessionCloseReason> close_reason(test::FakeClient& client) {
    auto packet = client.expect(Opcode::SMSG_SESSION_CLOSED);
    if (!packet) return std::nullopt;
    ByteBuffer copy(std::span(packet->payload.data()));
    return static_cast<SessionCloseReason>(copy.read_u8().value_or(0xFF));
}

void ping(test::FakeClient& client, std::uint32_t sequence = 1) {
    client.send(Opcode::CMSG_PING, [&](ByteBuffer& b) { b.write_u32(sequence); });
}

// Replaces the guard of system 23 with one that uses these limits and settings.
std::shared_ptr<network::NetworkGuard> install_guard(test::TestWorld& tw, const json& limits_json,
                                                     network::NetworkSettings settings = {}) {
    std::vector<std::string> errors;
    auto limits = network::OpcodeLimits::parse(limits_json, errors);
    TF_CHECK(errors.empty());
    auto guard = std::make_shared<network::NetworkGuard>(tw.world(), settings, std::move(limits));
    tw.world().services().provide<INetworkGuard>(guard);
    return guard;
}

}  // namespace

TF_TEST(net_installs_with_the_shipped_opcode_limits) {
    test::TestWorld tw({"s23_network"});
    TF_CHECK(tw.installed_ok());
    TF_CHECK(tw.world().services().get<INetworkGuard>() != nullptr);
}

TF_TEST(net_opcode_limits_reject_unknown_opcodes_and_bad_policies) {
    std::vector<std::string> errors;
    network::OpcodeLimits::parse(json::parse(R"({"default": {"per_second": 10, "policy": "kick"},
        "opcodes": {"CMSG_NOT_A_THING": {"per_second": 1, "policy": "drop"},
                    "CMSG_PING": {"per_second": 1, "policy": "ban"},
                    "CMSG_AUTH_SESSION": {"per_second": 0, "policy": "drop"}}})"),
                                 errors);
    TF_CHECK_EQ(errors.size(), 3u);

    errors.clear();
    auto limits = network::OpcodeLimits::parse(
        json::parse(R"({"default": {"per_second": 7, "policy": "log"}, "opcodes": {"CMSG_PING": {"per_second": 2, "policy": "drop"}}})"),
        errors);
    TF_CHECK(errors.empty());
    TF_CHECK_EQ(limits.limit_for(Opcode::CMSG_PING).per_second, 2u);
    TF_CHECK(limits.limit_for(Opcode::CMSG_PING).policy == network::LimitPolicy::drop);
    TF_CHECK_EQ(limits.limit_for(Opcode::CMSG_CHAR_ENUM).per_second, 7u);  // default
}

TF_TEST(net_rate_limit_drop_discards_and_resets_next_second) {
    test::TestWorld tw({"s23_network"});
    install_guard(tw, json::parse(R"({"opcodes": {"CMSG_PING": {"per_second": 2, "policy": "drop"}}})"));
    auto client = tw.connect();
    for (std::uint32_t i = 0; i < 5; ++i) ping(client, i);
    tw.tick();
    TF_CHECK_EQ(client.count(Opcode::SMSG_PONG), 2u);
    TF_CHECK(!client.session().close_requested());

    tw.advance(std::chrono::milliseconds(1000));  // next second: the counter starts again
    client.take_received();
    for (std::uint32_t i = 0; i < 3; ++i) ping(client, i);
    tw.tick();
    TF_CHECK_EQ(client.count(Opcode::SMSG_PONG), 2u);
}

TF_TEST(net_rate_limit_log_processes_everything) {
    test::TestWorld tw({"s23_network"});
    install_guard(tw, json::parse(R"({"opcodes": {"CMSG_PING": {"per_second": 1, "policy": "log"}}})"));
    auto client = tw.connect();
    const auto before = metrics().counter("net.limit.rate.log");
    for (std::uint32_t i = 0; i < 4; ++i) ping(client, i);
    tw.tick();
    TF_CHECK_EQ(client.count(Opcode::SMSG_PONG), 4u);
    TF_CHECK_EQ(metrics().counter("net.limit.rate.log") - before, 3u);
}

TF_TEST(net_rate_limit_kick_closes_with_protocol_error) {
    test::TestWorld tw({"s23_network"});
    install_guard(tw, json::parse(R"({"opcodes": {"CMSG_PING": {"per_second": 2, "policy": "kick"}}})"));
    auto client = tw.connect();
    for (std::uint32_t i = 0; i < 6; ++i) ping(client, i);
    tw.tick();
    TF_CHECK_EQ(client.count(Opcode::SMSG_PONG), 2u);  // nothing after the kick is processed
    TF_CHECK(close_reason(client) == SessionCloseReason::PROTOCOL_ERROR);
    TF_CHECK(client.session().close_requested());
}

TF_TEST(net_queue_overflow_closes_with_protocol_error) {
    // Pings over the shipped 4/s limit are dropped, but dropping also counts
    // towards the 100 packets per tick: what is left stays queued.
    test::TestWorld tw({"s23_network"}, "Network.MaxQueuedPackets = 10\n");
    auto calm = tw.connect();
    for (std::uint32_t i = 0; i < 10; ++i) ping(calm, i);
    auto flood = tw.connect();
    for (std::uint32_t i = 0; i < 150; ++i) ping(flood, i);  // 100 processed, 50 left > 10
    tw.tick();
    TF_CHECK(close_reason(flood) == SessionCloseReason::PROTOCOL_ERROR);
    TF_CHECK_EQ(calm.count(Opcode::SMSG_SESSION_CLOSED), 0u);

    test::TestWorld tw2({"s23_network"}, "Network.MaxQueuedBytes = 64\n");
    auto big = tw2.connect();
    for (std::uint32_t i = 0; i < 120; ++i) ping(big, i);  // 20 left x 8 bytes = 160 > 64
    tw2.tick();
    TF_CHECK(close_reason(big) == SessionCloseReason::PROTOCOL_ERROR);
}

TF_TEST(net_idle_timeouts_in_character_select_and_in_world) {
    test::TestWorld tw({"s23_network"}, "Network.CharacterSelectIdleSeconds = 30\nNetwork.InWorldIdleSeconds = 5\n");
    auto selecting = tw.connect();
    selecting.session().set_state(SessionState::authenticated);
    auto playing = tw.connect();
    tw.spawn_player(playing);
    auto pinging = tw.connect();
    tw.spawn_player(pinging, {.name = "Pinger"});

    for (int i = 0; i < 6; ++i) {  // 6 s: the pinging one keeps talking every second
        ping(pinging, static_cast<std::uint32_t>(i));
        tw.advance(std::chrono::milliseconds(1000));
    }
    TF_CHECK(close_reason(playing) == SessionCloseReason::IDLE);
    TF_CHECK_EQ(pinging.count(Opcode::SMSG_SESSION_CLOSED), 0u);
    TF_CHECK_EQ(selecting.count(Opcode::SMSG_SESSION_CLOSED), 0u);

    tw.advance(std::chrono::seconds(25));
    TF_CHECK(close_reason(selecting) == SessionCloseReason::IDLE);
    TF_CHECK_EQ(selecting.count(Opcode::SMSG_SESSION_CLOSED), 0u);  // only one close
}

TF_TEST(net_unauthenticated_sessions_are_left_to_system_01) {
    test::TestWorld tw({"s23_network"}, "Network.CharacterSelectIdleSeconds = 1\nNetwork.InWorldIdleSeconds = 1\n");
    auto client = tw.connect();
    tw.advance(std::chrono::seconds(5));
    TF_CHECK_EQ(client.count(Opcode::SMSG_SESSION_CLOSED), 0u);
}

TF_TEST(net_encryption_required_closes_plain_auth_session) {
    test::TestWorld tw({"s23_network"}, "World.EncryptPackets = 1\n");
    auto client = tw.connect();
    ping(client);  // pings are allowed before encryption
    client.send(Opcode::CMSG_AUTH_SESSION, [&](ByteBuffer& b) {
        b.write_bytes(crypto::from_hex(tw.make_ticket()).value());
        b.write_u32(kProtocolVersion);
    });
    tw.tick();
    TF_CHECK_EQ(client.count(Opcode::SMSG_PONG), 1u);
    TF_CHECK_EQ(client.count(Opcode::SMSG_AUTH_RESPONSE), 0u);
    TF_CHECK(close_reason(client) == SessionCloseReason::PROTOCOL_ERROR);
}

TF_TEST(net_encryption_start_with_valid_proof_installs_the_cipher) {
    test::TestWorld tw({"s23_network"}, "World.EncryptPackets = 1\n");
    const auto ticket = tw.make_ticket();
    const auto hash = crypto::sha256(ticket);
    const auto keys = net::derive_session_keys(hash);
    const auto id = net::ticket_id_of(hash);

    auto good = tw.connect();
    good.send(Opcode::CMSG_ENCRYPTION_START, [&](ByteBuffer& b) {
        b.write_bytes(id);
        b.write_bytes(net::key_proof(keys, id));
    });
    tw.tick();
    TF_CHECK(good.expect(Opcode::SMSG_ENCRYPTION_READY).has_value());
    TF_CHECK(good.session().cipher() != nullptr);
    TF_CHECK(tw.world().services().get<INetworkGuard>()->encrypted(good.session().id()));

    // Starting does not consume the ticket: the (encrypted) CMSG_AUTH_SESSION does.
    good.send(Opcode::CMSG_AUTH_SESSION, [&](ByteBuffer& b) {
        b.write_bytes(crypto::from_hex(ticket).value());
        b.write_u32(kProtocolVersion);
    });
    tw.tick();
    TF_CHECK(good.expect(Opcode::SMSG_AUTH_RESPONSE).has_value());
    TF_CHECK(good.session().state() == SessionState::authenticated);

    auto forged = tw.connect();  // right ticket id, wrong proof
    forged.send(Opcode::CMSG_ENCRYPTION_START, [&](ByteBuffer& b) {
        b.write_bytes(id);
        b.write_bytes(crypto::Bytes(32, 0xAB));
    });
    tw.tick();
    TF_CHECK(close_reason(forged) == SessionCloseReason::PROTOCOL_ERROR);
    TF_CHECK(forged.session().cipher() == nullptr);
}
