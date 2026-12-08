#include "common/net/packet_cipher.hpp"

#include "common/crypto.hpp"

#include <mbedtls/aes.h>
#include <mbedtls/hkdf.h>
#include <mbedtls/md.h>

#include <algorithm>
#include <array>
#include <stdexcept>
#include <string_view>

namespace tf::net {

namespace {

constexpr std::string_view kSalt = "tierras-fantasma/enet/v1";
constexpr std::string_view kInfo = "session-keys";
constexpr std::string_view kProofLabel = "key-proof";
constexpr std::size_t kBlock = 16;
constexpr std::size_t kTagSize = 32;

std::span<const std::uint8_t> bytes_of(std::string_view text) {
    return {reinterpret_cast<const std::uint8_t*>(text.data()), text.size()};
}

void put_u32(Bytes& out, std::uint32_t value) {
    for (int i = 0; i < 4; ++i) out.push_back(static_cast<std::uint8_t>(value >> (8 * i)));
}

std::uint32_t get_u32(const std::uint8_t* p) {
    return static_cast<std::uint32_t>(p[0]) | (static_cast<std::uint32_t>(p[1]) << 8) |
           (static_cast<std::uint32_t>(p[2]) << 16) | (static_cast<std::uint32_t>(p[3]) << 24);
}

// HMAC over channel | seq | iv | ciphertext (the sealed packet without its tag,
// with the channel in front so a packet cannot be moved to the other channel).
Bytes tag_of(const Bytes& mac_key, std::uint8_t channel, std::span<const std::uint8_t> seq_iv_ciphertext) {
    Bytes data;
    data.reserve(1 + seq_iv_ciphertext.size());
    data.push_back(channel);
    data.insert(data.end(), seq_iv_ciphertext.begin(), seq_iv_ciphertext.end());
    return crypto::hmac_sha256(mac_key, data);
}

Bytes aes_cbc(const Bytes& key, std::span<const std::uint8_t> iv_in, std::span<const std::uint8_t> input, bool encrypt) {
    mbedtls_aes_context aes;
    mbedtls_aes_init(&aes);
    const int key_rc = encrypt ? mbedtls_aes_setkey_enc(&aes, key.data(), 256) : mbedtls_aes_setkey_dec(&aes, key.data(), 256);
    std::array<unsigned char, kBlock> iv{};
    std::copy(iv_in.begin(), iv_in.end(), iv.begin());
    Bytes out(input.size());
    const int rc = key_rc != 0 ? key_rc
                               : mbedtls_aes_crypt_cbc(&aes, encrypt ? MBEDTLS_AES_ENCRYPT : MBEDTLS_AES_DECRYPT,
                                                       input.size(), iv.data(), input.data(), out.data());
    mbedtls_aes_free(&aes);
    if (rc != 0) throw std::runtime_error("AES-CBC failed");
    return out;
}

}  // namespace

SessionKeys derive_session_keys(std::span<const std::uint8_t> ticket_hash) {
    if (ticket_hash.size() != 32) throw std::invalid_argument("ticket hash must be 32 bytes");
    std::array<std::uint8_t, 128> okm{};
    const auto salt = bytes_of(kSalt);
    const auto info = bytes_of(kInfo);
    if (mbedtls_hkdf(mbedtls_md_info_from_type(MBEDTLS_MD_SHA256), salt.data(), salt.size(), ticket_hash.data(),
                     ticket_hash.size(), info.data(), info.size(), okm.data(), okm.size()) != 0) {
        throw std::runtime_error("HKDF failed");
    }
    auto slice = [&](std::size_t i) { return Bytes(okm.begin() + 32 * i, okm.begin() + 32 * (i + 1)); };
    return {slice(0), slice(1), slice(2), slice(3)};
}

Bytes ticket_id_of(std::span<const std::uint8_t> ticket_hash) {
    return Bytes(ticket_hash.begin(), ticket_hash.begin() + kTicketIdSize);
}

Bytes key_proof(const SessionKeys& keys, std::span<const std::uint8_t> ticket_id) {
    Bytes data(kProofLabel.begin(), kProofLabel.end());
    data.insert(data.end(), ticket_id.begin(), ticket_id.end());
    return crypto::hmac_sha256(keys.c2s_mac, data);
}

PacketCipher::PacketCipher(SessionKeys keys, CipherSide side) : keys_(std::move(keys)), side_(side) {}

Bytes PacketCipher::seal(std::uint8_t channel, std::span<const std::uint8_t> frame) {
    const auto iv = crypto::random_bytes(kBlock);
    return seal_with_iv(channel, frame, iv);
}

Bytes PacketCipher::seal_with_iv(std::uint8_t channel, std::span<const std::uint8_t> frame,
                                 std::span<const std::uint8_t> iv) {
    if (channel > 1 || iv.size() != kBlock) throw std::invalid_argument("bad channel or IV");
    // PKCS#7: always 1-16 bytes of padding, each with the padding length.
    Bytes padded(frame.begin(), frame.end());
    const auto pad = static_cast<std::uint8_t>(kBlock - frame.size() % kBlock);
    padded.insert(padded.end(), pad, pad);

    Bytes out;
    out.reserve(4 + kBlock + padded.size() + kTagSize);
    put_u32(out, next_send_[channel]++);
    out.insert(out.end(), iv.begin(), iv.end());
    const auto ciphertext = aes_cbc(send_enc(), iv, padded, true);
    out.insert(out.end(), ciphertext.begin(), ciphertext.end());
    const auto tag = tag_of(send_mac(), channel, out);
    out.insert(out.end(), tag.begin(), tag.end());
    return out;
}

std::optional<Bytes> PacketCipher::open(std::uint8_t channel, std::span<const std::uint8_t> sealed) {
    if (channel > 1) return std::nullopt;
    if (sealed.size() < 4 + kBlock + kBlock + kTagSize) return std::nullopt;
    const std::size_t body_size = sealed.size() - kTagSize;
    const std::size_t ciphertext_size = body_size - 4 - kBlock;
    if (ciphertext_size % kBlock != 0) return std::nullopt;

    // 1. Authenticate before touching the ciphertext (encrypt-then-MAC).
    const auto expected = tag_of(recv_mac(), channel, sealed.first(body_size));
    if (!crypto::equal_constant_time(expected, sealed.subspan(body_size))) return std::nullopt;

    // 2. Replays: exactly the next one on the reliable channel; newer on the unreliable one.
    const std::uint32_t seq = get_u32(sealed.data());
    const bool in_order = channel == 0 ? seq == last_recv_[channel] + 1 : seq > last_recv_[channel];
    if (!in_order) return std::nullopt;

    // 3. Decrypt and strip the padding.
    auto plain = aes_cbc(recv_enc(), sealed.subspan(4, kBlock), sealed.subspan(4 + kBlock, ciphertext_size), false);
    const std::uint8_t pad = plain.back();
    if (pad == 0 || pad > kBlock) return std::nullopt;
    for (std::size_t i = plain.size() - pad; i < plain.size(); ++i) {
        if (plain[i] != pad) return std::nullopt;
    }
    plain.resize(plain.size() - pad);
    last_recv_[channel] = seq;
    return plain;
}

}  // namespace tf::net
