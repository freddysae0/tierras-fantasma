#include "auth/auth_service.hpp"

#include "common/crypto.hpp"
#include "common/log.hpp"
#include "common/metrics.hpp"

#include <httplib.h>

#include <cctype>

namespace tf::auth {

using nlohmann::json;

namespace {

std::string token_hash(const std::string& token) { return crypto::to_hex(crypto::sha256(token)); }

bool valid_username(const std::string& name) {
    if (name.size() < 3 || name.size() > 16) return false;
    for (unsigned char c : name) {
        if (!std::isalnum(c) && c != '_') return false;
    }
    return true;
}

std::optional<std::string> string_field(const json& body, const char* key, std::size_t max_len) {
    auto it = body.find(key);
    if (it == body.end() || !it->is_string()) return std::nullopt;
    auto value = it->get<std::string>();
    if (value.size() > max_len) return std::nullopt;
    return value;
}

AuthService::Reply bad_request(const char* what) { return {400, {{"error", "BAD_REQUEST"}, {"detail", what}}}; }
AuthService::Reply unauthorized() { return {401, {{"error", "UNAUTHORIZED"}}}; }

}  // namespace

AuthService::AuthService(std::unique_ptr<db::Database> db, AuthSettings settings)
    : db_(std::move(db)), settings_(settings) {
    dummy_hash_ = crypto::argon2id_hash(crypto::to_hex(crypto::random_bytes(16)));
}

AuthService::Reply AuthService::register_account(const json& request) {
    const auto username = string_field(request, "username", 64);
    const auto password = string_field(request, "password", 128);
    if (!username || !password || !request.contains("client_version")) return bad_request("username, password, client_version");
    if (request["client_version"] != settings_.client_version) return {200, {{"result", "REGISTER_VERSION_INVALID"}}};
    if (!valid_username(*username)) return {200, {{"result", "REGISTER_INVALID_USERNAME"}}};
    if (password->size() < settings_.min_password_length) return {200, {{"result", "REGISTER_WEAK_PASSWORD"}}};

    const std::string hash = crypto::argon2id_hash(*password);  // slow: outside the lock
    std::lock_guard lock(mutex_);
    try {
        db_->prepare("INSERT INTO account (username, password_hash, created_at) VALUES (?1, ?2, ?3)")
            .bind(1, *username)
            .bind(2, hash)
            .bind(3, db::unix_now())
            .run();
    } catch (const db::DbError&) {
        return {200, {{"result", "REGISTER_USERNAME_TAKEN"}}};
    }
    const auto account_id = db_->last_insert_id();
    metrics().increment("auth.registered");
    log::info("auth.register", {{"result", "REGISTER_OK"}, {"account_id", account_id}});
    return {200, {{"result", "REGISTER_OK"}}};
}

AuthService::Reply AuthService::logon(const json& request) {
    const auto username = string_field(request, "username", 64);
    const auto password = string_field(request, "password", 128);
    if (!username || !password || !request.contains("client_version")) return bad_request("username, password, client_version");
    if (request["client_version"] != settings_.client_version) return {200, {{"result", "LOGON_VERSION_INVALID"}}};

    std::int64_t account_id = 0;
    std::string stored_hash;
    {
        std::lock_guard lock(mutex_);
        auto stmt = db_->prepare("SELECT id, password_hash FROM account WHERE username = ?1");
        stmt.bind(1, *username);
        if (stmt.step()) {
            account_id = stmt.column_int(0);
            stored_hash = stmt.column_text(1);
        }
    }
    // Unknown user: verify against a dummy hash anyway, so the response time
    // does not reveal which accounts exist (01 R13).
    const bool password_ok = crypto::argon2id_verify(account_id ? stored_hash : dummy_hash_, *password);
    if (!account_id || !password_ok) {
        metrics().increment("auth.logon_failed");
        log::info("auth.logon", {{"result", "LOGON_INVALID_CREDENTIALS"}});
        return {200, {{"result", "LOGON_INVALID_CREDENTIALS"}}};
    }

    const std::string token = crypto::to_hex(crypto::random_bytes(32));
    const auto now = db::unix_now();
    {
        std::lock_guard lock(mutex_);
        db_->prepare(
               "INSERT INTO auth_session (token_hash, account_id, created_at, last_seen_at, expires_at)"
               " VALUES (?1, ?2, ?3, ?3, ?4)")
            .bind(1, token_hash(token))
            .bind(2, account_id)
            .bind(3, now)
            .bind(4, now + settings_.session_idle_seconds)
            .run();
        db_->prepare("UPDATE account SET last_login_at = ?1 WHERE id = ?2").bind(1, now).bind(2, account_id).run();
    }
    metrics().increment("auth.logon_ok");
    log::info("auth.logon", {{"result", "LOGON_OK"}, {"account_id", account_id}});
    return {200, {{"result", "LOGON_OK"}, {"session_token", token}, {"expires_in", settings_.session_idle_seconds}}};
}

std::optional<std::uint32_t> AuthService::account_for_token(const std::string& bearer) {
    if (bearer.empty()) return std::nullopt;
    std::lock_guard lock(mutex_);
    const auto now = db::unix_now();
    auto stmt = db_->prepare(
        "UPDATE auth_session SET last_seen_at = ?1, expires_at = ?1 + ?2"
        " WHERE token_hash = ?3 AND expires_at >= ?1 RETURNING account_id");
    stmt.bind(1, now).bind(2, settings_.session_idle_seconds).bind(3, token_hash(bearer));
    if (!stmt.step()) return std::nullopt;
    return static_cast<std::uint32_t>(stmt.column_int(0));
}

// Realm list: the fields of SMSG_REALM_LIST (shared/protocol/opcodes.json
// enums RealmStatus and RealmPopulation), as JSON with the enum names.
AuthService::Reply AuthService::realms(const std::string& bearer) {
    const auto account_id = account_for_token(bearer);
    if (!account_id) return unauthorized();
    std::lock_guard lock(mutex_);
    json list = json::array();
    auto stmt = db_->prepare(
        "SELECT r.id, r.name, r.online, r.population FROM realmlist r, account a"
        " WHERE a.id = ?1 AND r.allowed_access_level <= a.access_level ORDER BY r.id");
    stmt.bind(1, *account_id);
    while (stmt.step()) {
        const double population = stmt.column_double(3);
        const char* level = population < 0.25 ? "POPULATION_LOW"
                            : population < 0.6 ? "POPULATION_MEDIUM"
                            : population < 0.95 ? "POPULATION_HIGH"
                                                : "POPULATION_FULL";
        const bool online = stmt.column_int(2) != 0;
        list.push_back({{"id", stmt.column_int(0)},
                        {"name", stmt.column_text(1)},
                        {"status", !online ? "REALM_OFFLINE" : population >= 0.95 ? "REALM_FULL" : "REALM_ONLINE"},
                        {"region", "ES"},
                        {"population", level},
                        {"characters", 0}});  // system 02 fills it (realmcharacters)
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

    std::lock_guard lock(mutex_);
    auto realm = db_->prepare(
        "SELECT r.address, r.port, r.online FROM realmlist r, account a"
        " WHERE r.id = ?1 AND a.id = ?2 AND r.allowed_access_level <= a.access_level");
    realm.bind(1, realm_id).bind(2, *account_id);
    if (!realm.step()) return {200, {{"result", "TICKET_UNKNOWN_REALM"}}};
    if (realm.column_int(2) == 0) return {200, {{"result", "TICKET_REALM_OFFLINE"}}};
    const std::string address = realm.column_text(0);
    const auto port = realm.column_int(1);

    // 32 random bytes. JSON carries them in hex; CMSG_AUTH_SESSION carries the raw bytes.
    const std::string ticket = crypto::to_hex(crypto::random_bytes(32));
    const auto now = db::unix_now();
    db_->prepare(
           "INSERT INTO realm_ticket (ticket_hash, account_id, realm_id, created_at, expires_at)"
           " VALUES (?1, ?2, ?3, ?4, ?5)")
        .bind(1, crypto::to_hex(crypto::sha256(ticket)))
        .bind(2, *account_id)
        .bind(3, realm_id)
        .bind(4, now)
        .bind(5, now + settings_.ticket_seconds)
        .run();
    log::info("auth.realm_ticket", {{"result", "TICKET_OK"}, {"account_id", *account_id}, {"realm_id", realm_id}});
    return {200,
            {{"result", "TICKET_OK"},
             {"ticket", ticket},
             {"address", address},
             {"port", port},
             {"expires_in", settings_.ticket_seconds}}};
}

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
    auto parse = [](const httplib::Request& req) -> std::optional<json> {
        auto body = json::parse(req.body, nullptr, false);
        if (body.is_discarded() || !body.is_object()) return std::nullopt;
        return body;
    };

    server.Post("/v1/register", [this, respond, parse](const httplib::Request& req, httplib::Response& res) {
        auto body = parse(req);
        respond(res, body ? register_account(*body) : bad_request("invalid JSON"));
    });
    server.Post("/v1/logon", [this, respond, parse](const httplib::Request& req, httplib::Response& res) {
        auto body = parse(req);
        respond(res, body ? logon(*body) : bad_request("invalid JSON"));
    });
    server.Get("/v1/realms", [this, respond](const httplib::Request& req, httplib::Response& res) {
        respond(res, realms(bearer_token(req)));
    });
    server.Post("/v1/realm-ticket", [this, respond, parse](const httplib::Request& req, httplib::Response& res) {
        auto body = parse(req);
        respond(res, body ? realm_ticket(bearer_token(req), *body) : bad_request("invalid JSON"));
    });
    server.Get("/v1/health", [](const httplib::Request&, httplib::Response& res) {
        res.set_content(R"({"status":"ok"})", "application/json");
    });
}

}  // namespace tf::auth
