// Packet framing, independent of the transport (ENet or WebSocket, still to
// be decided): a 4-byte header (opcode u16 + payload size u16, little-endian)
// followed by the payload.
#pragma once

#include "common/byte_buffer.hpp"
#include "common/opcodes.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

namespace tf {

constexpr std::size_t kHeaderSize = 4;
constexpr std::uint16_t kMaxPayloadSize = 16 * 1024;

struct PacketHeader {
    Opcode opcode;
    std::uint16_t size;
};

struct Packet {
    Opcode opcode;
    ByteBuffer payload;
};

std::array<std::uint8_t, kHeaderSize> encode_header(PacketHeader header);
// Rejects input shorter than the header and payloads above kMaxPayloadSize.
std::optional<PacketHeader> decode_header(std::span<const std::uint8_t> bytes);

}  // namespace tf
