// The authserver as an HTTPS + JSON service (docs/sistemas/01-cuentas-y-acceso.md).
// Like the REST login of TrinityCore master's bnetserver: log in over HTTPS,
// get a short-lived one-use ticket, present it to the worldserver over ENet.
//
// Routes (each CMSG/SMSG pair of the spec is one endpoint):
//   POST /v1/register                {username, password, client_version, email?, age_confirmed, privacy_version, rules_version}
//   POST /v1/logon                   {username, password, client_version, locale?}
//   GET  /v1/terms                   current privacy/rules versions and minimum age
//   GET  /v1/realms                  Authorization: Bearer <session_token>
//   POST /v1/realm-ticket            {realm_id}                              (Bearer)
//   POST /v1/account/password        {current_password, new_password}        (Bearer)
//   POST /v1/account/delete          {password}                              (Bearer)
//   POST /v1/account/export          {}                                      (Bearer)
//   POST /v1/account/recovery/request {email}
//   POST /v1/account/recovery/confirm {email, code, new_password}
//   GET  /v1/admin/export?account_id=N                                       (Bearer, permission account.export)
#pragma once

#include "auth/account_rules.hpp"
#include "auth/argon2_gate.hpp"
#include "auth/login_limiter.hpp"
#include "common/config.hpp"
#include "common/crypto.hpp"
#include "common/db/database.hpp"
#include "common/opcodes.hpp"

#include <nlohmann/json.hpp>

#include <cstdint>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <string>

namespace httplib {
class Server;
struct Request;
struct Response;
}  // namespace httplib

namespace tf::auth {

struct AuthSettings {
    std::uint32_t client_version = kProtocolVersion;
    std::int64_t session_idle_seconds = 300;  // R16
    std::int64_t ticket_seconds = 60;         // R21
    std::size_t tickets_per_minute = 3;       // R21 table

    // Registration (R4-R6)
    std::uint32_t minimum_age = 14;           // Auth.MinimumAge (declared, never the birth date)
    std::string privacy_version = "1";
    std::string rules_version = "1";
    std::size_t registrations_per_ip_per_day = 3;
    PasswordList common_passwords;            // R3 (data file)

    // Passwords and Argon2 (R7-R9)
    crypto::Argon2Params argon2;
    std::size_t argon2_max_concurrent = 2;
    std::size_t argon2_max_waiting = 16;

    LoginLimits login_limits;                 // R17-R19

    // RGPD and recovery (R40-R44)
    std::int64_t delete_grace_seconds = 14 * 24 * 3600;
    std::int64_t recovery_code_seconds = 30 * 60;
    std::size_t recovery_requests_per_hour = 3;
    int recovery_max_attempts = 5;

    // Key of the keyed BLAKE2b digests of IPs and emails (Auth.HashKey, 32
    // bytes in hex, local config only). Empty = random per process (warns:
    // IP bans would not survive a restart).
    crypto::Bytes hash_key;

    // Unix seconds. Empty = the real clock; tests inject their own.
    std::function<std::int64_t()> clock;
};

// Reads the Auth.* keys of authserver.conf (+ authserver.d/s01_accounts.conf.dist).
AuthSettings settings_from_config(const Config& config);

class AuthService {
public:
    AuthService(std::unique_ptr<db::Database> db, AuthSettings settings);

    // Registers every route on an httplib server (HTTP or HTTPS).
    void register_routes(httplib::Server& server);

    // The handlers, callable without HTTP (unit tests): JSON in, JSON + status
    // out. `ip` is the remote address; it is only used as a keyed digest.
    struct Reply {
        int status = 200;
        nlohmann::json body;
    };
    Reply register_account(const nlohmann::json& request, const std::string& ip = "");
    Reply logon(const nlohmann::json& request, const std::string& ip = "");
    Reply terms() const;
    Reply realms(const std::string& bearer_token);
    Reply realm_ticket(const std::string& bearer_token, const nlohmann::json& request);

    // Account routes (account_routes.cpp).
    Reply change_password(const std::string& bearer_token, const nlohmann::json& request, const std::string& ip = "");
    Reply request_deletion(const std::string& bearer_token, const nlohmann::json& request);
    Reply request_export(const std::string& bearer_token);
    Reply recovery_request(const nlohmann::json& request);
    Reply recovery_confirm(const nlohmann::json& request);
    Reply admin_export(const std::string& bearer_token, std::int64_t account_id);

    // Periodic work (every Auth.MaintenanceIntervalSeconds): expired
    // suspensions and mutes (R33), old sessions and tickets, deletions whose
    // grace period ended (R40) and the in-memory limiter.
    void run_maintenance();

    // Runs fn with the database under the service lock.
    template <class Fn>
    auto with_db(Fn&& fn) {
        std::lock_guard lock(mutex_);
        return fn(*db_);
    }
    // Account id of a valid session token (refreshes its idle timer), or nullopt.
    std::optional<std::uint32_t> account_for_token(const std::string& bearer_token);
    const AuthSettings& settings() const { return settings_; }
    Argon2Gate& argon2_gate() { return gate_; }
    std::string ip_digest(const std::string& ip) const { return keyed_digest(settings_.hash_key, "ip:" + ip); }
    std::string email_digest(const std::string& email) const { return keyed_digest(settings_.hash_key, "email:" + email); }
    std::int64_t now() const;

private:
    std::string hash_password(std::string_view password) const;
    nlohmann::json export_account(std::int64_t account_id);  // under the lock
    void execute_deletion(std::int64_t account_id);           // under the lock

    std::unique_ptr<db::Database> db_;
    AuthSettings settings_;
    std::mutex mutex_;
    std::string dummy_hash_;  // Argon2 of a random password, for unknown users (R13)
    LoginLimiter limiter_;
    RateLimit ticket_limit_;
    Argon2Gate gate_;
};

// Reads "Authorization: Bearer <token>"; empty if absent.
std::string bearer_token(const httplib::Request& request);

}  // namespace tf::auth
