// Validation rules of the account fields (docs/sistemas/01-cuentas-y-acceso.md,
// R2, R3, R5). Pure functions: no database, no clock.
#pragma once

#include "common/crypto.hpp"

#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_set>

namespace tf::auth {

// R2: 3-16 characters a-z, 0-9 and _, stored in lowercase. Upper case input
// is accepted and lowered ("ALDARA" is "aldara").
std::string normalize_username(std::string_view name);
bool valid_username(std::string_view normalized);

// R3: list of common passwords (data file, one per line, # comments).
using PasswordList = std::unordered_set<std::string>;
PasswordList load_password_list(const std::filesystem::path& file);

constexpr std::size_t kMinPasswordLength = 10;
constexpr std::size_t kMaxPasswordLength = 128;

// R3: 10-128 characters, not the username, not in the common list.
// No "one upper case and one symbol" rules.
bool acceptable_password(std::string_view password, std::string_view username, const PasswordList& common);

// R5: lowercase, no spaces around, one '@' with something on both sides and
// a dot in the domain, at most 254 characters. nullopt = invalid.
std::optional<std::string> normalize_email(std::string_view email);

// Keyed BLAKE2b digest in hex (S9): how IPs and emails are kept for bans,
// never in clear text.
std::string keyed_digest(const crypto::Bytes& key, std::string_view text);

// Argon2 parameters of a PHC string ($argon2id$v=19$m=..,t=..,p=..$...), or nullopt.
std::optional<crypto::Argon2Params> argon2_params_of(std::string_view phc);
// R8: true when the stored hash is weaker than the configured parameters.
bool needs_rehash(std::string_view phc, const crypto::Argon2Params& wanted);

}  // namespace tf::auth
