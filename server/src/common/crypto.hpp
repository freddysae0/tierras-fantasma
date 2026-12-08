// Small crypto toolbox on top of the vendored libraries (Mbed TLS, Argon2).
// Nothing here invents an algorithm: it only gives them readable names.
#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace tf::crypto {

using Bytes = std::vector<std::uint8_t>;

// Cryptographically secure random bytes (PSA / OS entropy).
Bytes random_bytes(std::size_t count);

std::string to_hex(std::span<const std::uint8_t> bytes);
std::optional<Bytes> from_hex(std::string_view hex);

Bytes sha256(std::span<const std::uint8_t> data);
Bytes sha256(std::string_view text);
Bytes hmac_sha256(std::span<const std::uint8_t> key, std::span<const std::uint8_t> data);

// Keyed BLAKE2b (from the Argon2 reference implementation).
Bytes blake2b_keyed(std::span<const std::uint8_t> key, std::span<const std::uint8_t> data, std::size_t out_len = 32);

// Constant-time comparison: the time does not depend on where they differ.
bool equal_constant_time(std::span<const std::uint8_t> a, std::span<const std::uint8_t> b);

// Argon2id password hashing in PHC format: $argon2id$v=19$m=...,t=...,p=...$salt$hash
struct Argon2Params {
    std::uint32_t memory_kib = 19 * 1024;  // OWASP 2023 minimum for Argon2id
    std::uint32_t iterations = 2;
    std::uint32_t parallelism = 1;
};
std::string argon2id_hash(std::string_view password, const Argon2Params& params = {});
bool argon2id_verify(const std::string& phc, std::string_view password);

}  // namespace tf::crypto
