// Encryption of ENet packets (docs/sistemas/23-protocolo-de-red.md R27-R31):
// unit tests and the shared vectors the Godot client must reproduce.
#include "common/crypto.hpp"
#include "common/net/enet_transport.hpp"
#include "common/net/packet_cipher.hpp"
#include "tests/tf_test.hpp"

#include <nlohmann/json.hpp>

#include <filesystem>
#include <fstream>
#include <string_view>

using namespace tf;

namespace {

std::vector<std::uint8_t> ping_frame(std::uint32_t sequence) {
    ByteBuffer payload;
    payload.write_u32(sequence);
    return net::frame(Packet{Opcode::CMSG_PING, payload});
}

struct Pair {
    net::PacketCipher client;
    net::PacketCipher server;
};

Pair make_pair(const std::string& ticket_hex) {
    const auto keys = net::derive_session_keys(crypto::sha256(ticket_hex));
    return {net::PacketCipher(keys, net::CipherSide::client), net::PacketCipher(keys, net::CipherSide::server)};
}

// HKDF written out with plain HMAC, to check derive_session_keys independently (RFC 5869).
crypto::Bytes hkdf_by_hand(const crypto::Bytes& ikm) {
    const std::string_view salt = "tierras-fantasma/enet/v1";
    const std::string_view info = "session-keys";
    const auto prk = crypto::hmac_sha256(std::span(reinterpret_cast<const std::uint8_t*>(salt.data()), salt.size()), ikm);
    crypto::Bytes okm, previous;
    for (std::uint8_t i = 1; okm.size() < 128; ++i) {
        crypto::Bytes block = previous;
        block.insert(block.end(), info.begin(), info.end());
        block.push_back(i);
        previous = crypto::hmac_sha256(prk, block);
        okm.insert(okm.end(), previous.begin(), previous.end());
    }
    return okm;
}

}  // namespace

TF_TEST(net_cipher_keys_follow_hkdf_sha256) {
    const auto hash = crypto::sha256(std::string(64, 'a'));
    const auto keys = net::derive_session_keys(hash);
    const auto okm = hkdf_by_hand(hash);
    TF_CHECK(keys.c2s_enc == crypto::Bytes(okm.begin(), okm.begin() + 32));
    TF_CHECK(keys.c2s_mac == crypto::Bytes(okm.begin() + 32, okm.begin() + 64));
    TF_CHECK(keys.s2c_enc == crypto::Bytes(okm.begin() + 64, okm.begin() + 96));
    TF_CHECK(keys.s2c_mac == crypto::Bytes(okm.begin() + 96, okm.end()));
}

TF_TEST(net_cipher_round_trip_both_directions_and_channels) {
    auto [client, server] = make_pair(std::string(64, 'b'));
    for (std::uint32_t i = 0; i < 3; ++i) {
        const auto frame = ping_frame(i);
        const auto sealed = client.seal(0, frame);
        TF_CHECK(sealed.size() >= frame.size() + 4 + 16 + 32);
        TF_CHECK(server.open(0, sealed) == std::optional<crypto::Bytes>(frame));
        const auto back = server.seal(1, frame);
        TF_CHECK(client.open(1, back) == std::optional<crypto::Bytes>(frame));
    }
    // A 16-byte-aligned frame still gets a full block of padding.
    const crypto::Bytes aligned(32, 0x42);
    TF_CHECK(server.open(0, client.seal(0, aligned)) == std::optional<crypto::Bytes>(aligned));
}

TF_TEST(net_cipher_rejects_tampering_wrong_key_and_wrong_channel) {
    auto [client, server] = make_pair(std::string(64, 'c'));
    auto sealed = client.seal(0, ping_frame(1));
    auto flipped = sealed;
    flipped[25] ^= 0x01;  // a ciphertext byte
    TF_CHECK(!server.open(0, flipped).has_value());
    TF_CHECK(!server.open(1, sealed).has_value());  // moved to the other channel

    auto [other_client, other_server] = make_pair(std::string(64, 'd'));
    TF_CHECK(!other_server.open(0, sealed).has_value());
    TF_CHECK(!client.open(0, sealed).has_value());  // own packet echoed back: other direction key
    TF_CHECK(server.open(0, sealed).has_value());   // the untouched one still opens
    TF_CHECK(!server.open(0, crypto::Bytes(10, 0)).has_value());
}

TF_TEST(net_cipher_rejects_replays_and_reordering_on_the_reliable_channel) {
    auto [client, server] = make_pair(std::string(64, 'e'));
    const auto first = client.seal(0, ping_frame(1));
    const auto second = client.seal(0, ping_frame(2));
    const auto third = client.seal(0, ping_frame(3));
    TF_CHECK(server.open(0, first).has_value());
    TF_CHECK(!server.open(0, first).has_value());  // replay
    TF_CHECK(!server.open(0, third).has_value());  // gap: reliable must be in order
    TF_CHECK(server.open(0, second).has_value());
    TF_CHECK(server.open(0, third).has_value());

    // Unreliable: losses are fine, going back is not.
    const auto u1 = client.seal(1, ping_frame(1));
    const auto u2 = client.seal(1, ping_frame(2));
    const auto u3 = client.seal(1, ping_frame(3));
    TF_CHECK(server.open(1, u3).has_value());
    TF_CHECK(!server.open(1, u2).has_value());
    TF_CHECK(!server.open(1, u1).has_value());
}

// shared/protocol/crypto_vectors.json: the Godot client checks the same bytes.
TF_TEST(net_cipher_matches_the_shared_vectors) {
    std::ifstream file(std::filesystem::path(TF_SHARED_DIR) / "protocol" / "crypto_vectors.json");
    TF_CHECK(file.good());
    if (!file) return;
    const auto v = nlohmann::json::parse(file);
    const std::string ticket = v["ticket_hex"];
    const auto hash = crypto::sha256(ticket);
    const auto keys = net::derive_session_keys(hash);
    TF_CHECK_EQ(crypto::to_hex(hash), v["ticket_hash"].get<std::string>());
    TF_CHECK_EQ(crypto::to_hex(keys.c2s_enc), v["c2s_enc"].get<std::string>());
    TF_CHECK_EQ(crypto::to_hex(keys.c2s_mac), v["c2s_mac"].get<std::string>());
    TF_CHECK_EQ(crypto::to_hex(keys.s2c_enc), v["s2c_enc"].get<std::string>());
    TF_CHECK_EQ(crypto::to_hex(keys.s2c_mac), v["s2c_mac"].get<std::string>());
    const auto id = net::ticket_id_of(hash);
    TF_CHECK_EQ(crypto::to_hex(id), v["ticket_id"].get<std::string>());
    TF_CHECK_EQ(crypto::to_hex(net::key_proof(keys, id)), v["proof"].get<std::string>());

    for (const auto& c : v["sealed"]) {
        const std::string side = c["side"];
        net::PacketCipher sender(keys, side == "client" ? net::CipherSide::client : net::CipherSide::server);
        net::PacketCipher receiver(keys, side == "client" ? net::CipherSide::server : net::CipherSide::client);
        const auto frame = crypto::from_hex(c["frame"].get<std::string>()).value();
        const auto iv = crypto::from_hex(c["iv"].get<std::string>()).value();
        const auto channel = c["channel"].get<std::uint8_t>();
        const auto sealed = sender.seal_with_iv(channel, frame, iv);
        TF_CHECK_EQ(crypto::to_hex(sealed), c["sealed"].get<std::string>());
        TF_CHECK(receiver.open(channel, sealed) == std::optional<crypto::Bytes>(frame));
    }
}
