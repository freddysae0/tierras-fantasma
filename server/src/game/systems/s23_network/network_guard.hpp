// The robustness layer of system 23 (docs/sistemas/23-protocolo-de-red.md):
//   - sees every packet before its handler (INetworkGuard): opcodes per second
//     (R21) and, with World.EncryptPackets = 1, encryption required (R31);
//   - once per tick: input queue limits (R20) and idle timeouts (R22);
//   - CMSG_ENCRYPTION_START: installs the cipher of the connection (R28-R29).
//
// The unauthenticated timeout (10 s without CMSG_AUTH_SESSION) belongs to
// system 01 (01 R25); this guard only times out authenticated and in-world sessions.
#pragma once

#include "common/net/packet_cipher.hpp"
#include "game/core/contracts/s23_network.hpp"
#include "game/systems/s23_network/opcode_limits.hpp"

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <unordered_map>

namespace tf {
class World;
}

namespace tf::network {

struct NetworkSettings {
    std::size_t max_queued_packets = 2000;          // Network.MaxQueuedPackets
    std::size_t max_queued_bytes = 1024 * 1024;     // Network.MaxQueuedBytes
    std::chrono::seconds character_select_idle{900};  // Network.CharacterSelectIdleSeconds (0 = never)
    std::chrono::seconds in_world_idle{120};          // Network.InWorldIdleSeconds (0 = never)
    bool encrypt_packets = false;                     // World.EncryptPackets
};

class NetworkGuard final : public INetworkGuard {
public:
    NetworkGuard(World& world, NetworkSettings settings, OpcodeLimits limits);

    // INetworkGuard
    bool allow(Session& session, const Packet& packet) override;
    bool encrypted(std::uint64_t session_id) const override;

    void on_session_opened(std::uint64_t session_id);
    void on_session_closed(std::uint64_t session_id);
    void update();

    // CMSG_ENCRYPTION_START (registered only with encrypt_packets).
    void handle_encryption_start(Session& session, Packet& packet);

    const NetworkSettings& settings() const { return settings_; }

private:
    struct SessionNet {
        std::uint64_t last_received_ms = 0;
        OpcodeCounter counter;
        bool encryption_started = false;
        bool encrypted = false;
    };
    SessionNet& state_of(std::uint64_t session_id);

    World& world_;
    NetworkSettings settings_;
    OpcodeLimits limits_;
    std::unordered_map<std::uint64_t, SessionNet> sessions_;
};

}  // namespace tf::network
