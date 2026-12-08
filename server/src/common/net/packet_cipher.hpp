// Encryption of whole ENet packets (docs/sistemas/23-protocolo-de-red.md, R27-R31).
//
// Built only from primitives the Godot client also has (AESContext,
// HMACContext, HashingContext): AES-256-CBC + HMAC-SHA256, encrypt-then-MAC,
// with a sequence number per direction and channel against replays.
//
//   keys   = HKDF-SHA256(salt "tierras-fantasma/enet/v1", ikm H, info "session-keys", 128 bytes)
//            H = SHA-256 of the ticket's hex text (the bytes of auth.realm_ticket.ticket_hash)
//   sealed = seq u32 | iv 16 | AES-256-CBC(PKCS#7(frame)) | HMAC(mac_key, channel u8 | seq | iv | ciphertext)
//
// The frame inside is the usual plain packet (opcode u16 + size u16 + payload).
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace tf::net {

using Bytes = std::vector<std::uint8_t>;

constexpr std::size_t kTicketIdSize = 8;
constexpr std::size_t kSealOverhead = 4 + 16 + 16 + 32;  // seq + iv + max padding + tag

struct SessionKeys {
    Bytes c2s_enc, c2s_mac, s2c_enc, s2c_mac;  // 32 bytes each
};

// H -> the four keys (R27). H must be 32 bytes.
SessionKeys derive_session_keys(std::span<const std::uint8_t> ticket_hash);
// The first 8 bytes of H: what the client reveals to find its ticket (R28).
Bytes ticket_id_of(std::span<const std::uint8_t> ticket_hash);
// HMAC-SHA256(c2s_mac, "key-proof" | ticket_id): the client proves it knows H (R28).
Bytes key_proof(const SessionKeys& keys, std::span<const std::uint8_t> ticket_id);

enum class CipherSide : std::uint8_t { server, client };

class PacketCipher {
public:
    PacketCipher(SessionKeys keys, CipherSide side);

    // Encrypts and authenticates one plain frame for `channel` (0 or 1).
    Bytes seal(std::uint8_t channel, std::span<const std::uint8_t> frame);
    // Same, with a fixed IV (only for the shared test vectors).
    Bytes seal_with_iv(std::uint8_t channel, std::span<const std::uint8_t> frame, std::span<const std::uint8_t> iv);
    // Checks the tag and the sequence, then decrypts. nullopt = reject the packet
    // (forged, replayed, out of order on the reliable channel, bad padding).
    std::optional<Bytes> open(std::uint8_t channel, std::span<const std::uint8_t> sealed);

private:
    const Bytes& send_enc() const { return side_ == CipherSide::server ? keys_.s2c_enc : keys_.c2s_enc; }
    const Bytes& send_mac() const { return side_ == CipherSide::server ? keys_.s2c_mac : keys_.c2s_mac; }
    const Bytes& recv_enc() const { return side_ == CipherSide::server ? keys_.c2s_enc : keys_.s2c_enc; }
    const Bytes& recv_mac() const { return side_ == CipherSide::server ? keys_.c2s_mac : keys_.s2c_mac; }

    SessionKeys keys_;
    CipherSide side_;
    std::array<std::uint32_t, 2> next_send_{1, 1};  // per channel
    std::array<std::uint32_t, 2> last_recv_{0, 0};  // per channel
};

}  // namespace tf::net
