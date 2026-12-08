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
#include <unordered_map>
#include <vector>

namespace tf {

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
};

class Session {
public:
    explicit Session(std::uint64_t id) : id_(id) {}

    std::uint64_t id() const { return id_; }
    SessionState state() const { return state_; }
    void set_state(SessionState state) { state_ = state; }

    void queue(Packet packet) { inbox_.push_back(std::move(packet)); }
    std::size_t pending() const { return inbox_.size(); }

    // Processes at most max_packets queued packets.
    SessionUpdateResult update(const OpcodeTable& table, std::size_t max_packets);

    // Outgoing packets; the transport layer will drain this.
    void send(Packet packet) { outbox_.push_back(std::move(packet)); }
    const std::vector<Packet>& outbox() const { return outbox_; }
    std::vector<Packet> take_outbox();

private:
    std::uint64_t id_;
    SessionState state_ = SessionState::unauthenticated;
    std::deque<Packet> inbox_;
    std::vector<Packet> outbox_;
};

// CMSG_PING -> SMSG_PONG echoing the u32 sequence number (accepted in any state).
void handle_ping(Session& session, Packet& packet);

}  // namespace tf
