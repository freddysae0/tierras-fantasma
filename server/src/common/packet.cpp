#include "common/packet.hpp"

namespace tf {

std::array<std::uint8_t, kHeaderSize> encode_header(PacketHeader header) {
    const auto op = static_cast<std::uint16_t>(header.opcode);
    return {static_cast<std::uint8_t>(op & 0xFF), static_cast<std::uint8_t>(op >> 8),
            static_cast<std::uint8_t>(header.size & 0xFF), static_cast<std::uint8_t>(header.size >> 8)};
}

std::optional<PacketHeader> decode_header(std::span<const std::uint8_t> bytes) {
    if (bytes.size() < kHeaderSize) return std::nullopt;
    const auto op = static_cast<std::uint16_t>(bytes[0] | (bytes[1] << 8));
    const auto size = static_cast<std::uint16_t>(bytes[2] | (bytes[3] << 8));
    if (size > kMaxPayloadSize) return std::nullopt;
    return PacketHeader{static_cast<Opcode>(op), size};
}

}  // namespace tf
