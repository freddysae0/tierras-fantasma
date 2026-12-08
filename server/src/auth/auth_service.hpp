// The authserver as an HTTPS + JSON service (docs/sistemas/23-protocolo-de-red.md,
// 01-cuentas-y-acceso.md). Like the REST login of TrinityCore master's
// bnetserver: log in over HTTPS, get a short-lived one-use ticket, present it
// to the worldserver over ENet.
//
// This file is the core flow. System 01 adds bans, rate limits, recovery,
// RGPD... as more routes and checks (server/src/auth/ is shared with it).
#pragma once

#include "common/config.hpp"
#include "common/db/database.hpp"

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
    std::uint32_t client_version = 1;
    std::int64_t session_idle_seconds = 300;  // 01 R16
    std::int64_t ticket_seconds = 60;         // 01 R21
    std::size_t min_password_length = 8;
};

class AuthService {
public:
    AuthService(std::unique_ptr<db::Database> db, AuthSettings settings);

    // Registers every route on an httplib server (HTTP or HTTPS).
    void register_routes(httplib::Server& server);

    // The handlers, callable without HTTP (unit tests): JSON in, JSON + status out.
    struct Reply {
        int status = 200;
        nlohmann::json body;
    };
    Reply register_account(const nlohmann::json& request);
    Reply logon(const nlohmann::json& request);
    Reply realms(const std::string& bearer_token);
    Reply realm_ticket(const std::string& bearer_token, const nlohmann::json& request);

    // Runs fn with the database under the service lock (01 uses it for its routes).
    template <class Fn>
    auto with_db(Fn&& fn) {
        std::lock_guard lock(mutex_);
        return fn(*db_);
    }
    // Account id of a valid session token (refreshes its idle timer), or nullopt.
    std::optional<std::uint32_t> account_for_token(const std::string& bearer_token);
    const AuthSettings& settings() const { return settings_; }

private:
    std::unique_ptr<db::Database> db_;
    AuthSettings settings_;
    std::mutex mutex_;
    std::string dummy_hash_;  // Argon2 of a random password, for unknown users (01 R13)
};

// Reads "Authorization: Bearer <token>"; empty if absent.
std::string bearer_token(const httplib::Request& request);

}  // namespace tf::auth
