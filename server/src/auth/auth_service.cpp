#include "auth/auth_service.hpp"

#include "auth/account_store.hpp"
#include "common/log.hpp"
#include "common/metrics.hpp"

#include <httplib.h>

#include <chrono>
#include <filesystem>

namespace tf::auth {

using nlohmann::json;

namespace {

std::string token_hash(const std::string& token) { return crypto::to_hex(crypto::sha256(token)); }

std::optional<std::string> string_field(const json& body, const char* key, std::size_t max_len) {
    auto it = body.find(key);
    if (it == body.end() || !it->is_string()) return std::nullopt;
    auto value = it->get<std::string>();
    if (value.size() > max_len) return std::nullopt;
    return value;
}

AuthService::Reply bad_request(const char* what) { return {400, {{"error", "BAD_REQUEST"}, {"detail", what}}}; }
AuthService::Reply unauthorized() { return {401, {{"error", "UNAUTHORIZED"}}}; }

AuthService::Reply register_result(const char* result) {
    metrics().increment(std::string("auth_register_total.") + result);
    if (std::string_view(result) != "REGISTER_OK") log::info("auth.register", {{"result", result}});
    return {200, {{"result", result}}};
}

std::int64_t elapsed_ms(std::chrono::steady_clock::time_point since) {
    return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - since).count();
}

}  // namespace

AuthSettings settings_from_config(const Config& config) {
    AuthSettings s;
    s.client_version = static_cast<std::uint32_t>(config.get_int("Auth.ClientVersion", kProtocolVersion));
    s.session_idle_seconds = config.get_int("Auth.SessionIdleSeconds", 300);
    s.ticket_seconds = config.get_int("Auth.TicketSeconds", 60);
    s.tickets_per_minute = static_cast<std::size_t>(config.get_int("Auth.TicketsPerMinute", 3));
    s.minimum_age = static_cast<std::uint32_t>(config.get_int("Auth.MinimumAge", 14));
    s.privacy_version = config.get_string("Auth.PrivacyVersion", "1");
    s.rules_version = config.get_string("Auth.RulesVersion", "1");
    s.registrations_per_ip_per_day = static_cast<std::size_t>(config.get_int("Auth.RegistrationsPerIpPerDay", 3));
    const auto list = config.get_string("Auth.CommonPasswordsFile",
                                        (std::filesystem::path(TF_DATA_DIR) / "s01_accounts" / "common_passwords.txt").string());
    s.common_passwords = load_password_list(list);
    if (s.common_passwords.empty()) log::warn("auth.common_passwords_missing", {{"file", list}});
    s.argon2.memory_kib = static_cast<std::uint32_t>(config.get_int("Auth.Argon2MemoryKiB", 19 * 1024));
    s.argon2.iterations = static_cast<std::uint32_t>(config.get_int("Auth.Argon2Iterations", 2));
    s.argon2.parallelism = static_cast<std::uint32_t>(config.get_int("Auth.Argon2Parallelism", 1));
    s.argon2_max_concurrent = static_cast<std::size_t>(config.get_int("Auth.Argon2MaxConcurrent", 2));
    s.argon2_max_waiting = static_cast<std::size_t>(config.get_int("Auth.Argon2MaxWaiting", 16));
    s.login_limits.window_seconds = config.get_int("Auth.LoginWindowSeconds", 15 * 60);
    s.login_limits.max_account_failures = static_cast<std::size_t>(config.get_int("Auth.MaxAccountFailures", 5));
    s.login_limits.max_ip_failures = static_cast<std::size_t>(config.get_int("Auth.MaxIpFailures", 20));
    s.login_limits.lock_seconds = config.get_int("Auth.LoginLockSeconds", 15 * 60);
    s.delete_grace_seconds = config.get_int("Auth.DeleteGraceDays", 14) * 24 * 3600;
    s.recovery_code_seconds = config.get_int("Auth.RecoveryCodeSeconds", 30 * 60);
    s.recovery_requests_per_hour = static_cast<std::size_t>(config.get_int("Auth.RecoveryRequestsPerHour", 3));
    s.recovery_max_attempts = static_cast<int>(config.get_int("Auth.RecoveryMaxAttempts", 5));
    const auto key = crypto::from_hex(config.get_string("Auth.HashKey", ""));
    if (key && key->size() >= 16) s.hash_key = *key;
    return s;
}

AuthService::AuthService(std::unique_ptr<db::Database> db, AuthSettings settings)
    : db_(std::move(db)),
      settings_(std::move(settings)),
      limiter_(settings_.login_limits),
      ticket_limit_(settings_.tickets_per_minute, 60),
      gate_(settings_.argon2_max_concurrent, settings_.argon2_max_waiting) {
    if (settings_.hash_key.empty()) {
        settings_.hash_key = crypto::random_bytes(32);
        log::warn("auth.hash_key_ephemeral", {{"hint", "set Auth.HashKey (64 hex chars) in authserver.conf"}});
    }
    dummy_hash_ = hash_password(crypto::to_hex(crypto::random_bytes(16)));
}

std::int64_t AuthService::now() const { return settings_.clock ? settings_.clock() : db::unix_now(); }

std::string AuthService::hash_password(std::string_view password) const {
    return crypto::argon2id_hash(password, settings_.argon2);
}

AuthService::Reply AuthService::terms() const {
    return {200,
            {{"minimum_age", settings_.minimum_age},
             {"privacy_version", settings_.privacy_version},
             {"rules_version", settings_.rules_version}}};
}

// ------------------------------------------------------------ register ---

AuthService::Reply AuthService::register_account(const json& request, const std::string& ip) {
    const auto started = std::chrono::steady_clock::now();
    const auto raw_username = string_field(request, "username", 64);
    const auto password = string_field(request, "password", kMaxPasswordLength + 1);
    if (!raw_username || !password || !request.contains("client_version")) return bad_request("username, password, client_version");
    if (request["client_version"] != settings_.client_version) return register_result("REGISTER_VERSION_INVALID");

    const auto ip_hash = ip_digest(ip);
    const auto t = now();
    {
        std::lock_guard lock(mutex_);
        // A banned IP gets the same answer as one over the limit (R6, R34).
        auto count = db_->prepare("SELECT COUNT(*) FROM account_registration WHERE ip_hash = ?1 AND created_at > ?2");
        count.bind(1, ip_hash).bind(2, t - 24 * 3600);
        count.step();
        if (store::ip_banned(*db_, ip_hash, t) ||
            static_cast<std::size_t>(count.column_int(0)) >= settings_.registrations_per_ip_per_day) {
            return register_result("REGISTER_RATE_LIMITED");
        }
    }

    const auto username = normalize_username(*raw_username);
    if (!valid_username(username)) return register_result("REGISTER_INVALID_USERNAME");
    if (!acceptable_password(*password, username, settings_.common_passwords)) return register_result("REGISTER_WEAK_PASSWORD");

    std::optional<std::string> email;
    if (request.contains("email") && !request["email"].is_null() && request["email"] != "") {
        const auto raw_email = string_field(request, "email", 320);
        if (raw_email) email = normalize_email(*raw_email);
        if (!email) return register_result("REGISTER_INVALID_EMAIL");
    }

    // R4: the minimum age declaration and the current versions of the privacy
    // policy and the rules. Only the date and the versions are stored.
    const bool age_confirmed = request.value("age_confirmed", false) == true;
    if (!age_confirmed || request.value("privacy_version", std::string()) != settings_.privacy_version ||
        request.value("rules_version", std::string()) != settings_.rules_version) {
        return register_result("REGISTER_TERMS_REQUIRED");
    }

    {
        std::lock_guard lock(mutex_);
        auto taken = db_->prepare("SELECT 1 FROM account WHERE username = ?1");
        taken.bind(1, username);
        if (taken.step()) return register_result("REGISTER_USERNAME_TAKEN");
    }

    std::string hash;
    {
        auto slot = gate_.try_enter();
        if (!slot) return register_result("REGISTER_SERVER_BUSY");
        hash = hash_password(*password);  // slow: outside the lock
    }

    std::lock_guard lock(mutex_);
    const auto email_hash = email ? std::optional(email_digest(*email)) : std::nullopt;
    if (email) {
        // R5 and R41: an email already registered, or of a banned and deleted
        // account, gets the same answer as a good registration and creates nothing.
        auto used = db_->prepare("SELECT 1 FROM account WHERE email = ?1");
        used.bind(1, *email);
        if (used.step() || store::email_banned(*db_, *email_hash, t)) {
            metrics().increment("auth_register_total.REGISTER_OK");
            log::info("auth.register", {{"result", "REGISTER_OK"}, {"created", false}, {"duration_ms", elapsed_ms(started)}});
            return {200, {{"result", "REGISTER_OK"}}};
        }
    }
    try {
        db::Transaction tx(*db_);
        auto insert = db_->prepare(
            "INSERT INTO account (username, password_hash, created_at, password_changed_at, email, email_hash,"
            " age_confirmed_at, privacy_version, rules_version) VALUES (?1, ?2, ?3, ?3, ?4, ?5, ?3, ?6, ?7)");
        insert.bind(1, username).bind(2, hash).bind(3, t).bind(6, settings_.privacy_version).bind(7, settings_.rules_version);
        if (email) {
            insert.bind(4, *email).bind(5, *email_hash);
        } else {
            insert.bind_null(4).bind_null(5);
        }
        insert.run();
        db_->prepare("INSERT INTO account_registration (ip_hash, created_at) VALUES (?1, ?2)").bind(1, ip_hash).bind(2, t).run();
        tx.commit();
    } catch (const db::DbError& e) {
        constexpr int kConstraint = 19;  // SQLITE_CONSTRAINT, without its extended part
        if ((e.code & 0xff) != kConstraint) throw;
        return register_result("REGISTER_USERNAME_TAKEN");  // lost a race for the same name
    }
    const auto account_id = db_->last_insert_id();
    metrics().increment("auth_register_total.REGISTER_OK");
    log::info("auth.register", {{"result", "REGISTER_OK"}, {"account_id", account_id}, {"duration_ms", elapsed_ms(started)}});
    return {200, {{"result", "REGISTER_OK"}}};
}

// --------------------------------------------------------------- logon ---

AuthService::Reply AuthService::logon(const json& request, const std::string& ip) {
    const auto raw_username = string_field(request, "username", 64);
    const auto password = string_field(request, "password", kMaxPasswordLength + 1);
    if (!raw_username || !password || !request.contains("client_version")) return bad_request("username, password, client_version");

    auto finish = [](const char* result, json body, std::int64_t account_id = 0) {
        metrics().increment(std::string("auth_logon_total.") + result);
        if (account_id) {
            log::info("auth.logon", {{"result", result}, {"account_id", account_id}});
        } else {
            log::info("auth.logon", {{"result", result}});
        }
        body["result"] = result;
        return Reply{200, std::move(body)};
    };

    // R12: the version is checked before looking at the account.
    if (request["client_version"] != settings_.client_version) return finish("LOGON_VERSION_INVALID", json::object());

    const auto username = normalize_username(*raw_username);
    const auto ip_hash = ip_digest(ip);
    const auto t = now();

    // R18, R34: banned IPs and blocks are answered without computing Argon2.
    bool ip_is_banned = false;
    {
        std::lock_guard lock(mutex_);
        ip_is_banned = store::ip_banned(*db_, ip_hash, t);
    }
    if (ip_is_banned) return finish("LOGON_BANNED", {{"reason", ""}});
    if (const auto block = limiter_.blocked(username, ip_hash, t)) {
        metrics().increment(std::string("auth_rate_limited_total.") + block->scope);
        log::info("auth.rate_limited", {{"scope", block->scope}, {"remaining_s", block->remaining_seconds}});
        return finish("LOGON_RATE_LIMITED", {{"retry_after", block->remaining_seconds}});
    }

    std::int64_t account_id = 0;
    std::string stored_hash;
    bool deletion_pending = false;
    {
        std::lock_guard lock(mutex_);
        auto stmt = db_->prepare("SELECT id, password_hash, delete_requested_at IS NOT NULL FROM account WHERE username = ?1");
        stmt.bind(1, username);
        if (stmt.step()) {
            account_id = stmt.column_int(0);
            stored_hash = stmt.column_text(1);
            deletion_pending = stmt.column_int(2) != 0;
        }
    }

    // R9: wait for a turn in the Argon2 queue, or refuse at once if it is full.
    auto slot = gate_.try_enter();
    if (!slot) {
        log::warn("auth.argon2_busy", {{"queue_depth", gate_.depth()}});
        return finish("LOGON_SERVER_BUSY", json::object());
    }
    const auto argon2_started = std::chrono::steady_clock::now();
    // R13: unknown user -> verify against a dummy hash anyway, so the response
    // time does not reveal which accounts exist.
    const bool password_ok = crypto::argon2id_verify(account_id ? stored_hash : dummy_hash_, *password);
    const auto argon2_ms = elapsed_ms(argon2_started);
    if (!account_id || !password_ok) {
        limiter_.record_failure(username, ip_hash, t);
        return finish("LOGON_INVALID_CREDENTIALS", json::object());
    }

    // R14: banned or suspended, with the reason meant for the player.
    std::optional<store::ActiveBan> ban;
    {
        std::lock_guard lock(mutex_);
        ban = store::active_ban(*db_, account_id, t);
    }
    if (ban) {
        if (ban->kind == store::BanKind::ban) return finish("LOGON_BANNED", {{"reason", ban->player_reason}}, account_id);
        return finish("LOGON_SUSPENDED", {{"reason", ban->player_reason}, {"ends_at", ban->expires_at}}, account_id);
    }
    limiter_.record_success(username);

    // R8: parameters raised since this hash was made -> hash again now.
    std::string new_hash;
    if (needs_rehash(stored_hash, settings_.argon2)) new_hash = hash_password(*password);
    slot.reset();

    const std::string token = crypto::to_hex(crypto::random_bytes(32));
    {
        std::lock_guard lock(mutex_);
        db_->prepare(
               "INSERT INTO auth_session (token_hash, account_id, created_at, last_seen_at, expires_at)"
               " VALUES (?1, ?2, ?3, ?3, ?4)")
            .bind(1, token_hash(token))
            .bind(2, account_id)
            .bind(3, t)
            .bind(4, t + settings_.session_idle_seconds)
            .run();
        auto update = db_->prepare(
            "UPDATE account SET last_login_at = ?1, last_ip_hash = ?2, delete_requested_at = NULL,"
            " locale = COALESCE(?3, locale) WHERE id = ?4");
        update.bind(1, t).bind(2, ip_hash).bind(4, account_id);
        const auto locale = string_field(request, "locale", 5);
        if (locale) {
            update.bind(3, *locale);
        } else {
            update.bind_null(3);
        }
        update.run();
        if (!new_hash.empty()) {
            db_->prepare("UPDATE account SET password_hash = ?1 WHERE id = ?2").bind(1, new_hash).bind(2, account_id).run();
        }
    }
    // R15: a correct login cancels a pending deletion and says so.
    if (deletion_pending) log::info("auth.account_delete", {{"account_id", account_id}, {"stage", "cancelled"}});
    metrics().increment("auth_logon_total.LOGON_OK");
    log::info("auth.logon", {{"result", "LOGON_OK"},
                             {"account_id", account_id},
                             {"argon2_ms", argon2_ms},
                             {"rehashed", !new_hash.empty()},
                             {"client_build", settings_.client_version}});
    return {200,
            {{"result", "LOGON_OK"},
             {"session_token", token},
             {"expires_in", settings_.session_idle_seconds},
             {"deletion_cancelled", deletion_pending}}};
}

std::optional<std::uint32_t> AuthService::account_for_token(const std::string& bearer) {
    if (bearer.empty()) return std::nullopt;
    std::lock_guard lock(mutex_);
    const auto t = now();
    auto stmt = db_->prepare(
        "UPDATE auth_session SET last_seen_at = ?1, expires_at = ?1 + ?2"
        " WHERE token_hash = ?3 AND expires_at >= ?1 RETURNING account_id");
    stmt.bind(1, t).bind(2, settings_.session_idle_seconds).bind(3, token_hash(bearer));
    if (!stmt.step()) return std::nullopt;
    return static_cast<std::uint32_t>(stmt.column_int(0));
}

// ------------------------------------------------------ realms, ticket ---

// Realm list: the fields of SMSG_REALM_LIST (shared/protocol/opcodes.json
// enums RealmStatus and RealmPopulation), as JSON with the enum names.
AuthService::Reply AuthService::realms(const std::string& bearer) {
    const auto account_id = account_for_token(bearer);
    if (!account_id) return unauthorized();
    std::lock_guard lock(mutex_);
    json list = json::array();
    auto stmt = db_->prepare(
        "SELECT r.id, r.name, r.online, r.population, r.allowed_access_level, COALESCE(c.num_chars, 0)"
        " FROM realmlist r LEFT JOIN realm_characters c ON c.realm_id = r.id AND c.account_id = ?1 ORDER BY r.id");
    stmt.bind(1, *account_id);
    while (stmt.step()) {
        const auto realm_id = static_cast<std::int32_t>(stmt.column_int(0));
        // R20: realms above the account's level in that realm are not listed.
        if (stmt.column_int(4) > store::access_level(*db_, *account_id, realm_id)) continue;
        const double population = stmt.column_double(3);
        const char* level = population < 0.25 ? "POPULATION_LOW"
                            : population < 0.6 ? "POPULATION_MEDIUM"
                            : population < 0.95 ? "POPULATION_HIGH"
                                                : "POPULATION_FULL";
        const bool online = stmt.column_int(2) != 0;
        list.push_back({{"id", realm_id},
                        {"name", stmt.column_text(1)},
                        {"status", !online ? "REALM_OFFLINE" : population >= 0.95 ? "REALM_FULL" : "REALM_ONLINE"},
                        {"region", "ES"},
                        {"population", level},
                        {"characters", stmt.column_int(5)}});
    }
    return {200, {{"realms", list}}};
}

AuthService::Reply AuthService::realm_ticket(const std::string& bearer, const json& request) {
    const auto account_id = account_for_token(bearer);
    if (!account_id) return unauthorized();
    if (!request.contains("realm_id") || !request["realm_id"].is_number_integer() || request["realm_id"].get<std::int64_t>() <= 0) {
        return bad_request("realm_id");
    }
    const auto realm_id = request["realm_id"].get<std::uint32_t>();
    const auto t = now();
    if (!ticket_limit_.allow(std::to_string(*account_id), t)) return {200, {{"result", "TICKET_RATE_LIMITED"}}};

    std::lock_guard lock(mutex_);
    // Reads and then writes: it takes the turn to write from the start. If the worldserver
    // wrote in between, SQLite would refuse the insert at once, without waiting.
    db::Transaction tx(*db_);
    auto realm = db_->prepare("SELECT address, port, online, allowed_access_level FROM realmlist WHERE id = ?1");
    realm.bind(1, realm_id);
    if (!realm.step() || realm.column_int(3) > store::access_level(*db_, *account_id, static_cast<std::int32_t>(realm_id))) {
        return {200, {{"result", "TICKET_UNKNOWN_REALM"}}};
    }
    if (realm.column_int(2) == 0) return {200, {{"result", "TICKET_REALM_OFFLINE"}}};
    const std::string address = realm.column_text(0);
    const auto port = realm.column_int(1);

    // 32 random bytes. JSON carries them in hex; CMSG_AUTH_SESSION carries the raw bytes.
    const std::string ticket = crypto::to_hex(crypto::random_bytes(32));
    db_->prepare(
           "INSERT INTO realm_ticket (ticket_hash, account_id, realm_id, created_at, expires_at)"
           " VALUES (?1, ?2, ?3, ?4, ?5)")
        .bind(1, crypto::to_hex(crypto::sha256(ticket)))
        .bind(2, *account_id)
        .bind(3, realm_id)
        .bind(4, t)
        .bind(5, t + settings_.ticket_seconds)
        .run();
    tx.commit();
    log::info("auth.realm_ticket", {{"result", "TICKET_OK"}, {"account_id", *account_id}, {"realm_id", realm_id}});
    return {200,
            {{"result", "TICKET_OK"},
             {"ticket", ticket},
             {"address", address},
             {"port", port},
             {"expires_in", settings_.ticket_seconds}}};
}

// -------------------------------------------------------------- routes ---

std::string bearer_token(const httplib::Request& request) {
    const auto header = request.get_header_value("Authorization");
    constexpr std::string_view prefix = "Bearer ";
    if (header.size() <= prefix.size() || header.compare(0, prefix.size(), prefix) != 0) return {};
    return header.substr(prefix.size());
}

void AuthService::register_routes(httplib::Server& server) {
    auto respond = [](httplib::Response& res, const Reply& reply) {
        res.status = reply.status;
        res.set_content(reply.body.dump(), "application/json");
    };
    // Whatever goes wrong inside a route is a 500, but never a silent one.
    server.set_exception_handler([respond](const httplib::Request& req, httplib::Response& res, std::exception_ptr failure) {
        std::string error = "unknown";
        try {
            std::rethrow_exception(failure);
        } catch (const std::exception& e) {
            error = e.what();
        } catch (...) {
        }
        log::error("auth.route_failed", {{"path", req.path}, {"error", error}});
        respond(res, {500, {{"error", "internal_error"}}});
    });
    auto parse = [](const httplib::Request& req) -> std::optional<json> {
        auto body = json::parse(req.body, nullptr, false);
        if (body.is_discarded() || !body.is_object()) return std::nullopt;
        return body;
    };
    // POST routes with a JSON body: handler(req, body) -> Reply.
    auto post = [&server, respond, parse](const char* path, std::function<Reply(const httplib::Request&, const json&)> handler) {
        server.Post(path, [respond, parse, handler](const httplib::Request& req, httplib::Response& res) {
            auto body = parse(req);
            try {
                respond(res, body ? handler(req, *body) : bad_request("invalid JSON"));
            } catch (const json::exception&) {  // a field of the wrong type is the client's fault
                respond(res, bad_request("wrong type"));
            }
        });
    };

    post("/v1/register", [this](const httplib::Request& req, const json& body) { return register_account(body, req.remote_addr); });
    post("/v1/logon", [this](const httplib::Request& req, const json& body) { return logon(body, req.remote_addr); });
    post("/v1/realm-ticket", [this](const httplib::Request& req, const json& body) { return realm_ticket(bearer_token(req), body); });
    post("/v1/account/password", [this](const httplib::Request& req, const json& body) {
        return change_password(bearer_token(req), body, req.remote_addr);
    });
    post("/v1/account/delete", [this](const httplib::Request& req, const json& body) { return request_deletion(bearer_token(req), body); });
    post("/v1/account/export", [this](const httplib::Request& req, const json&) { return request_export(bearer_token(req)); });
    post("/v1/account/recovery/request", [this](const httplib::Request&, const json& body) { return recovery_request(body); });
    post("/v1/account/recovery/confirm", [this](const httplib::Request&, const json& body) { return recovery_confirm(body); });

    server.Get("/v1/realms", [this, respond](const httplib::Request& req, httplib::Response& res) {
        respond(res, realms(bearer_token(req)));
    });
    server.Get("/v1/terms", [this, respond](const httplib::Request&, httplib::Response& res) { respond(res, terms()); });
    server.Get("/v1/admin/export", [this, respond](const httplib::Request& req, httplib::Response& res) {
        std::int64_t account_id = 0;
        try {
            account_id = std::stoll(req.get_param_value("account_id"));
        } catch (const std::exception&) {
            respond(res, bad_request("account_id"));
            return;
        }
        respond(res, admin_export(bearer_token(req), account_id));
    });
    server.Get("/v1/health", [](const httplib::Request&, httplib::Response& res) {
        res.set_content(R"({"status":"ok"})", "application/json");
    });
}

}  // namespace tf::auth
