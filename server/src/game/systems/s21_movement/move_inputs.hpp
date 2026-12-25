// Per-player movement state of system 21, kept as components on the entity
// (docs/sistemas/21, R5-R11): the queue of inputs received from the client and
// the server-side speed.
#pragma once

#include "common/packet.hpp"
#include "game/core/entity.hpp"

#include <cstdint>
#include <deque>

namespace tf::movement {

struct MoveInput {
    std::uint32_t sequence = 0;
    std::uint8_t direction = 0;
    std::uint8_t flags = 0;  // bit 0 = run
};

struct MoveInputs : Component {
    std::deque<MoveInput> queue;         // oldest first; one is applied per tick
    std::uint32_t last_received = 0;     // sequences can only go forward
    // Rate limit by time window, not by tick: after a slow tick the client's
    // inputs of two frames arrive together and must not be dropped.
    std::uint64_t window_start_ms = 0;
    std::uint32_t accepted_in_window = 0;
    std::uint32_t idle_ticks = 0;        // ticks in a row without an input
    std::uint32_t last_applied = 0;
    // Carried (IMovement::carry) without an input to answer: the client has to be told.
    enum class Carried : std::uint8_t { no, now, before } carried = Carried::no;
};

// Server-side speed in tiles per second, set through IMovement::set_speed.
// Missing = the default speed of the entity's type (configuration).
struct MoveSpeed : Component {
    float tiles_per_second = 0.0f;
};

// SMSG_MOVE_ACK: the good position of the player after simulating up to
// `sequence`. Normally unreliable (a newer one replaces an older one); reliable
// after a teleport, so it cannot be lost.
inline Packet make_move_ack(std::uint32_t sequence, const Position& position, float speed, std::uint8_t channel) {
    Packet packet{Opcode::SMSG_MOVE_ACK, {}};
    packet.payload.write_u32(sequence);
    packet.payload.write_f32(position.x);
    packet.payload.write_f32(position.y);
    packet.payload.write_f32(speed);
    packet.channel = channel;
    return packet;
}

}  // namespace tf::movement
