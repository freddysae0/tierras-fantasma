// One Session per connected client, with its queue of incoming packets.
// Like WorldSession in the WoW emulators: every opcode has a handler and the
// minimum session state in which it is accepted. Anything received in the
// wrong state, or unknown, is dropped and logged.
#pragma once

#include "common/packet.hpp"

#include <cstddef>
#include <cstdint>
#include <deque>
#include <functional>
#include <memory>
#include <unordered_map>
#include <vector>

namespace tf {

namespace net {
class PacketCipher;
}

// Ordered: a session in a later state may send opcodes of earlier states.
enum class SessionState : std::uint8_t {
    unauthenticated = 0,  // connected, token not validated yet
    authenticated = 1,    // token valid, choosing a character
    in_world = 2,         // playing with a character
};

const char* session_state_name(SessionState state);

class Session;
using OpcodeHandler = std::function<void(Session&, Packet&)>;

class OpcodeTable {
public:
    struct Entry {
        SessionState required_state;
        OpcodeHandler handler;
    };

    void add(Opcode opcode, SessionState required_state, OpcodeHandler handler);
    const Entry* find(Opcode opcode) const;

private:
    std::unordered_map<std::uint16_t, Entry> entries_;
};

struct SessionUpdateResult {
    std::size_t processed = 0;
    std::size_t dropped_wrong_state = 0;
    std::size_t dropped_unknown = 0;
    std::size_t dropped_by_filter = 0;
};

// Looks at every packet before its handler (docs/sistemas/23-protocolo-de-red.md):
// opcodes per second, encryption required... Returns false to drop the packet.
// It may close the session (Session::close); then nothing else is processed.
class PacketFilter {
public:
    virtual ~PacketFilter() = default;
    virtual bool allow(Session& session, const Packet& packet) = 0;
};

class Session {
public:
    explicit Session(std::uint64_t id) : id_(id) {}

    std::uint64_t id() const { return id_; }
    SessionState state() const { return state_; }
    void set_state(SessionState state) { state_ = state; }

    // Set by CMSG_AUTH_SESSION once the ticket is valid (0 = none yet).
    std::uint32_t account_id() const { return account_id_; }
    void set_account_id(std::uint32_t id) { account_id_ = id; }
    // Guid of the character in the world (0 = none). See game/core/entity.hpp.
    std::uint64_t player_guid() const { return player_guid_; }
    void set_player_guid(std::uint64_t guid) { player_guid_ = guid; }
    // auth.account.access_level, loaded with CMSG_AUTH_SESSION: 0 player,
    // 1 moderator, 2 GM, 3 administrator (docs/sistemas/19-gm-y-moderacion.md).
    std::uint8_t access_level() const { return access_level_; }
    void set_access_level(std::uint8_t level) { access_level_ = level; }

    // Asks the transport to close this connection after sending the outbox.
    void request_close() { close_requested_ = true; }
    bool close_requested() const { return close_requested_; }
    // Sends SMSG_SESSION_CLOSED with the reason, then asks the transport to
    // close once it is delivered (spec 23 R23). Counts net.session_closed.<REASON>.
    // Does nothing if the session is already closing.
    void close(SessionCloseReason reason);

    void queue(Packet packet) {
        inbox_bytes_ += packet.payload.size() + kHeaderSize;
        inbox_.push_back(std::move(packet));
    }
    std::size_t pending() const { return inbox_.size(); }
    std::size_t pending_bytes() const { return inbox_bytes_; }  // header + payload of the queued packets

    // Processes at most max_packets queued packets. Stops as soon as the session
    // is closing (spec 23 R19). filter (optional) sees each packet first.
    SessionUpdateResult update(const OpcodeTable& table, std::size_t max_packets, PacketFilter* filter = nullptr);

    // Encryption of this connection (spec 23 R27-R31); nullptr = plain packets.
    const std::shared_ptr<net::PacketCipher>& cipher() const { return cipher_; }
    void set_cipher(std::shared_ptr<net::PacketCipher> cipher) { cipher_ = std::move(cipher); }

    // Outgoing packets; the transport layer will drain this.
    void send(Packet packet) { outbox_.push_back(std::move(packet)); }
    const std::vector<Packet>& outbox() const { return outbox_; }
    std::vector<Packet> take_outbox();

private:
    std::uint64_t id_;
    SessionState state_ = SessionState::unauthenticated;
    std::uint32_t account_id_ = 0;
    std::uint64_t player_guid_ = 0;
    std::uint8_t access_level_ = 0;
    bool close_requested_ = false;
    std::deque<Packet> inbox_;
    std::size_t inbox_bytes_ = 0;
    std::vector<Packet> outbox_;
    std::shared_ptr<net::PacketCipher> cipher_;
};

// CMSG_PING -> SMSG_PONG echoing the u32 sequence number (accepted in any state).
void handle_ping(Session& session, Packet& packet);

// "IDLE", "PROTOCOL_ERROR"... (for logs and metrics).
const char* session_close_reason_name(SessionCloseReason reason);

}  // namespace tf
