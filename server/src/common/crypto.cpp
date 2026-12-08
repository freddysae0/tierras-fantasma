#include "common/crypto.hpp"

#include "common/tls_init.hpp"

#include <argon2.h>
#include <blake2/blake2.h>
#include <mbedtls/md.h>
#include <psa/crypto.h>

#include <mutex>
#include <stdexcept>

namespace tf::crypto {

namespace {

void ensure_psa() { init_mbedtls(); }

}  // namespace

Bytes random_bytes(std::size_t count) {
    ensure_psa();
    Bytes out(count);
    if (count > 0 && psa_generate_random(out.data(), out.size()) != PSA_SUCCESS) {
        throw std::runtime_error("psa_generate_random failed");
    }
    return out;
}

std::string to_hex(std::span<const std::uint8_t> bytes) {
    static constexpr char digits[] = "0123456789abcdef";
    std::string out;
    out.reserve(bytes.size() * 2);
    for (auto b : bytes) {
        out.push_back(digits[b >> 4]);
        out.push_back(digits[b & 0x0F]);
    }
    return out;
}

std::optional<Bytes> from_hex(std::string_view hex) {
    if (hex.size() % 2 != 0) return std::nullopt;
    auto nibble = [](char c) -> int {
        if (c >= '0' && c <= '9') return c - '0';
        if (c >= 'a' && c <= 'f') return c - 'a' + 10;
        if (c >= 'A' && c <= 'F') return c - 'A' + 10;
        return -1;
    };
    Bytes out(hex.size() / 2);
    for (std::size_t i = 0; i < out.size(); ++i) {
        const int hi = nibble(hex[2 * i]);
        const int lo = nibble(hex[2 * i + 1]);
        if (hi < 0 || lo < 0) return std::nullopt;
        out[i] = static_cast<std::uint8_t>((hi << 4) | lo);
    }
    return out;
}

Bytes sha256(std::span<const std::uint8_t> data) {
    Bytes out(32);
    mbedtls_md(mbedtls_md_info_from_type(MBEDTLS_MD_SHA256), data.data(), data.size(), out.data());
    return out;
}

Bytes sha256(std::string_view text) {
    return sha256(std::span(reinterpret_cast<const std::uint8_t*>(text.data()), text.size()));
}

Bytes hmac_sha256(std::span<const std::uint8_t> key, std::span<const std::uint8_t> data) {
    Bytes out(32);
    mbedtls_md_hmac(mbedtls_md_info_from_type(MBEDTLS_MD_SHA256), key.data(), key.size(), data.data(), data.size(),
                    out.data());
    return out;
}

Bytes blake2b_keyed(std::span<const std::uint8_t> key, std::span<const std::uint8_t> data, std::size_t out_len) {
    Bytes out(out_len);
    if (blake2b(out.data(), out.size(), data.data(), data.size(), key.data(), key.size()) != 0) {
        throw std::runtime_error("blake2b failed");
    }
    return out;
}

bool equal_constant_time(std::span<const std::uint8_t> a, std::span<const std::uint8_t> b) {
    if (a.size() != b.size()) return false;
    std::uint8_t diff = 0;
    for (std::size_t i = 0; i < a.size(); ++i) diff |= static_cast<std::uint8_t>(a[i] ^ b[i]);
    return diff == 0;
}

std::string argon2id_hash(std::string_view password, const Argon2Params& params) {
    const Bytes salt = random_bytes(16);
    constexpr std::size_t hash_len = 32;
    const std::size_t encoded_len = argon2_encodedlen(params.iterations, params.memory_kib, params.parallelism,
                                                      static_cast<std::uint32_t>(salt.size()), hash_len, Argon2_id);
    std::string encoded(encoded_len, '\0');
    const int rc = ::argon2id_hash_encoded(params.iterations, params.memory_kib, params.parallelism, password.data(),
                                         password.size(), salt.data(), salt.size(), hash_len, encoded.data(),
                                         encoded.size());
    if (rc != ARGON2_OK) throw std::runtime_error(argon2_error_message(rc));
    encoded.resize(encoded.find('\0'));
    return encoded;
}

bool argon2id_verify(const std::string& phc, std::string_view password) {
    return ::argon2id_verify(phc.c_str(), password.data(), password.size()) == ARGON2_OK;
}

}  // namespace tf::crypto
