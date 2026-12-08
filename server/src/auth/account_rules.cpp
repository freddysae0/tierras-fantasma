#include "auth/account_rules.hpp"

#include <algorithm>
#include <cctype>
#include <fstream>

namespace tf::auth {

namespace {

std::string lower(std::string_view text) {
    std::string out(text);
    std::transform(out.begin(), out.end(), out.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return out;
}

std::string_view trim(std::string_view text) {
    while (!text.empty() && std::isspace(static_cast<unsigned char>(text.front()))) text.remove_prefix(1);
    while (!text.empty() && std::isspace(static_cast<unsigned char>(text.back()))) text.remove_suffix(1);
    return text;
}

}  // namespace

std::string normalize_username(std::string_view name) { return lower(name); }

bool valid_username(std::string_view name) {
    if (name.size() < 3 || name.size() > 16) return false;
    return std::all_of(name.begin(), name.end(), [](unsigned char c) {
        return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_';
    });
}

PasswordList load_password_list(const std::filesystem::path& file) {
    PasswordList list;
    std::ifstream in(file);
    std::string line;
    while (std::getline(in, line)) {
        const auto entry = trim(line);
        if (entry.empty() || entry.front() == '#') continue;
        list.insert(lower(entry));
    }
    return list;
}

bool acceptable_password(std::string_view password, std::string_view username, const PasswordList& common) {
    if (password.size() < kMinPasswordLength || password.size() > kMaxPasswordLength) return false;
    const auto lowered = lower(password);
    if (lowered == lower(username)) return false;
    return !common.contains(lowered);
}

std::optional<std::string> normalize_email(std::string_view email) {
    const auto value = lower(trim(email));
    if (value.empty() || value.size() > 254) return std::nullopt;
    if (std::any_of(value.begin(), value.end(), [](unsigned char c) { return std::isspace(c) || c < 0x20; })) return std::nullopt;
    const auto at = value.find('@');
    if (at == std::string::npos || at == 0 || value.find('@', at + 1) != std::string::npos) return std::nullopt;
    const auto domain = std::string_view(value).substr(at + 1);
    const auto dot = domain.find('.');
    if (dot == std::string_view::npos || dot == 0 || dot == domain.size() - 1) return std::nullopt;
    return value;
}

std::string keyed_digest(const crypto::Bytes& key, std::string_view text) {
    const auto* data = reinterpret_cast<const std::uint8_t*>(text.data());
    return crypto::to_hex(crypto::blake2b_keyed(key, std::span(data, text.size())));
}

std::optional<crypto::Argon2Params> argon2_params_of(std::string_view phc) {
    // $argon2id$v=19$m=19456,t=2,p=1$salt$hash
    const auto m = phc.find("$m=");
    if (m == std::string_view::npos) return std::nullopt;
    crypto::Argon2Params params;
    unsigned long values[3] = {0, 0, 0};
    const char keys[3] = {'m', 't', 'p'};
    std::size_t pos = m + 1;
    for (int i = 0; i < 3; ++i) {
        if (pos + 2 > phc.size() || phc[pos] != keys[i] || phc[pos + 1] != '=') return std::nullopt;
        pos += 2;
        std::size_t digits = 0;
        while (pos + digits < phc.size() && std::isdigit(static_cast<unsigned char>(phc[pos + digits]))) {
            values[i] = values[i] * 10 + static_cast<unsigned long>(phc[pos + digits] - '0');
            ++digits;
        }
        if (digits == 0) return std::nullopt;
        pos += digits + 1;  // skip ',' or '$'
    }
    params.memory_kib = static_cast<std::uint32_t>(values[0]);
    params.iterations = static_cast<std::uint32_t>(values[1]);
    params.parallelism = static_cast<std::uint32_t>(values[2]);
    return params;
}

bool needs_rehash(std::string_view phc, const crypto::Argon2Params& wanted) {
    const auto params = argon2_params_of(phc);
    if (!params) return true;
    return params->memory_kib < wanted.memory_kib || params->iterations < wanted.iterations ||
           params->parallelism < wanted.parallelism;
}

}  // namespace tf::auth
