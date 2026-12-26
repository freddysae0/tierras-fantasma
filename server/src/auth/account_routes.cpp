// Account routes of the authserver (docs/sistemas/01-cuentas-y-acceso.md):
// password change (R10), deletion with a grace period (R40), RGPD export
// (R42), recovery by code (R43-R44) and the periodic maintenance (R33, R40).
#include "auth/account_store.hpp"
#include "auth/auth_service.hpp"
#include "common/log.hpp"
#include "common/metrics.hpp"

#include <cctype>
#include <vector>

namespace tf::auth {

using nlohmann::json;

namespace {

std::string token_hash(const std::string& token) { return crypto::to_hex(crypto::sha256(token)); }

AuthService::Reply account_result(const char* operation, const char* result, json extra = json::object()) {
    metrics().increment(std::string("auth_account_total.") + operation + "." + result);
    extra["operation"] = operation;
    extra["result"] = result;
    return {200, std::move(extra)};
}

std::optional<std::string> string_field(const json& body, const char* key, std::size_t max_len) {
    auto it = body.find(key);
    if (it == body.end() || !it->is_string()) return std::nullopt;
    auto value = it->get<std::string>();
    if (value.size() > max_len) return std::nullopt;
    return value;
}

AuthService::Reply unauthorized() { return {401, {{"error", "UNAUTHORIZED"}}}; }
AuthService::Reply bad_request(const char* what) { return {400, {{"error", "BAD_REQUEST"}, {"detail", what}}}; }

// 8 characters without the ambiguous ones (0/O, 1/I). 32 symbols: a byte
// masked with 31 picks one without bias.
std::string new_recovery_code() {
    static constexpr char kAlphabet[] = "ABCDEFGHJKLMNPQRSTUVWXYZ23456789";
    std::string code;
    for (auto byte : crypto::random_bytes(8)) code.push_back(kAlphabet[byte & 31]);
    return code;
}

std::string upper(std::string text) {
    for (auto& c : text) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    return text;
}

struct AccountRow {
    std::int64_t id = 0;
    std::string username;
    std::string password_hash;
    bool deletion_pending = false;
};

std::optional<AccountRow> account_row(db::Database& db, std::int64_t account_id) {
    auto stmt = db.prepare("SELECT id, username, password_hash, delete_requested_at IS NOT NULL FROM account WHERE id = ?1");
    stmt.bind(1, account_id);
    if (!stmt.step()) return std::nullopt;
    return AccountRow{stmt.column_int(0), stmt.column_text(1), stmt.column_text(2), stmt.column_int(3) != 0};
}

}  // namespace

// ----------------------------------------------------- password change ---

AuthService::Reply AuthService::change_password(const std::string& bearer, const json& request, const std::string& ip) {
    constexpr const char* op = "password";
    const auto account_id = account_for_token(bearer);
    if (!account_id) return unauthorized();
    const auto current = string_field(request, "current_password", kMaxPasswordLength + 1);
    const auto wanted = string_field(request, "new_password", kMaxPasswordLength + 1);
    if (!current || !wanted) return bad_request("current_password, new_password");

    std::optional<AccountRow> row;
    {
        std::lock_guard lock(mutex_);
        row = account_row(*db_, *account_id);
    }
    if (!row) return unauthorized();
    const auto ip_hash = ip_digest(ip);
    const auto t = now();
    if (limiter_.blocked(row->username, ip_hash, t)) return account_result(op, "ACCOUNT_RATE_LIMITED");

    auto slot = gate_.try_enter();
    if (!slot) return account_result(op, "ACCOUNT_SERVER_BUSY");
    // A wrong current password counts as a failed login (R17 via the R10 table).
    if (!crypto::argon2id_verify(row->password_hash, *current)) {
        limiter_.record_failure(row->username, ip_hash, t);
        return account_result(op, "ACCOUNT_INVALID_PASSWORD");
    }
    if (!acceptable_password(*wanted, row->username, settings_.common_passwords)) return account_result(op, "ACCOUNT_WEAK_PASSWORD");
    const auto hash = hash_password(*wanted);
    slot.reset();

    int closed = 0;
    {
        std::lock_guard lock(mutex_);
        db::Transaction tx(*db_);
        db_->prepare("UPDATE account SET password_hash = ?1, password_changed_at = ?2 WHERE id = ?3")
            .bind(1, hash)
            .bind(2, t)
            .bind(3, row->id)
            .run();
        // R10: every other session and every unused realm ticket is closed.
        closed = store::revoke_sessions(*db_, row->id, token_hash(bearer));
        tx.commit();
    }
    log::info("auth.password_changed", {{"account_id", row->id}, {"via", "change"}, {"sessions_closed", closed}});
    return account_result(op, "ACCOUNT_OK", {{"sessions_closed", closed}});
}

// ------------------------------------------------------------ deletion ---

AuthService::Reply AuthService::request_deletion(const std::string& bearer, const json& request) {
    constexpr const char* op = "delete";
    const auto account_id = account_for_token(bearer);
    if (!account_id) return unauthorized();
    const auto password = string_field(request, "password", kMaxPasswordLength + 1);
    if (!password) return bad_request("password");

    std::optional<AccountRow> row;
    {
        std::lock_guard lock(mutex_);
        row = account_row(*db_, *account_id);
    }
    if (!row) return unauthorized();
    if (row->deletion_pending) return account_result(op, "ACCOUNT_DELETE_PENDING");
    {
        auto slot = gate_.try_enter();
        if (!slot) return account_result(op, "ACCOUNT_SERVER_BUSY");
        if (!crypto::argon2id_verify(row->password_hash, *password)) return account_result(op, "ACCOUNT_INVALID_PASSWORD");
    }
    const auto t = now();
    {
        std::lock_guard lock(mutex_);
        db_->prepare("UPDATE account SET delete_requested_at = ?1 WHERE id = ?2").bind(1, t).bind(2, row->id).run();
    }
    log::info("auth.account_delete", {{"account_id", row->id}, {"stage", "requested"}});
    return account_result(op, "ACCOUNT_OK", {{"delete_at", t + settings_.delete_grace_seconds}});
}

void AuthService::execute_deletion(std::int64_t account_id) {
    db::Transaction tx(*db_);
    // R41: bans survive only as the email digest, so the same email cannot
    // register again while the ban lasts.
    db_->prepare("UPDATE account_ban SET account_id = NULL WHERE account_id = ?1").bind(1, account_id).run();
    db_->prepare("INSERT OR REPLACE INTO account_deletion (account_id, executed_at) VALUES (?1, ?2)")
        .bind(1, account_id)
        .bind(2, now())
        .run();
    db_->prepare("DELETE FROM realm_ticket WHERE account_id = ?1").bind(1, account_id).run();
    db_->prepare("DELETE FROM auth_session WHERE account_id = ?1").bind(1, account_id).run();
    // Sessions, tickets, access, overrides, mutes and recovery codes go with it
    // (ON DELETE CASCADE); the audit keeps only the numeric id.
    db_->prepare("DELETE FROM account WHERE id = ?1").bind(1, account_id).run();
    tx.commit();
    log::info("auth.account_delete", {{"account_id", account_id}, {"stage", "executed"}});
}

// -------------------------------------------------------------- export ---

AuthService::Reply AuthService::request_export(const std::string& bearer) {
    const auto account_id = account_for_token(bearer);
    if (!account_id) return unauthorized();
    {
        std::lock_guard lock(mutex_);
        db_->prepare("INSERT INTO data_export_request (account_id, requested_at) VALUES (?1, ?2)")
            .bind(1, *account_id)
            .bind(2, now())
            .run();
    }
    log::info("auth.export_requested", {{"account_id", *account_id}});
    return account_result("export", "ACCOUNT_OK");
}

json AuthService::export_account(std::int64_t account_id) {
    json out;
    auto acc = db_->prepare(
        "SELECT id, username, email, locale, created_at, last_login_at, password_changed_at, age_confirmed_at,"
        " privacy_version, rules_version, delete_requested_at FROM account WHERE id = ?1");
    acc.bind(1, account_id);
    if (!acc.step()) return nullptr;
    auto text_or_null = [&](int i) -> json { return acc.column_is_null(i) ? json(nullptr) : json(acc.column_text(i)); };
    auto int_or_null = [&](int i) -> json { return acc.column_is_null(i) ? json(nullptr) : json(acc.column_int(i)); };
    out["account"] = {{"id", acc.column_int(0)},
                      {"username", acc.column_text(1)},
                      {"email", text_or_null(2)},
                      {"locale", acc.column_text(3)},
                      {"created_at", acc.column_int(4)},
                      {"last_login_at", int_or_null(5)},
                      {"password_changed_at", int_or_null(6)},
                      {"age_confirmed_at", int_or_null(7)},
                      {"privacy_version", text_or_null(8)},
                      {"rules_version", text_or_null(9)},
                      {"delete_requested_at", int_or_null(10)}};
    out["access"] = json::array();
    auto access = db_->prepare("SELECT realm_id, access_level, granted_at FROM account_access WHERE account_id = ?1");
    access.bind(1, account_id);
    while (access.step()) {
        out["access"].push_back({{"realm_id", access.column_int(0)}, {"access_level", access.column_int(1)}, {"granted_at", access.column_int(2)}});
    }
    out["sanctions"] = json::array();
    auto bans = db_->prepare(
        "SELECT kind, created_at, expires_at, player_reason, active FROM account_ban WHERE account_id = ?1 ORDER BY id");
    bans.bind(1, account_id);
    while (bans.step()) {
        out["sanctions"].push_back({{"kind", bans.column_int(0) == 2 ? "ban" : "suspension"},
                                    {"created_at", bans.column_int(1)},
                                    {"expires_at", bans.column_is_null(2) ? json(nullptr) : json(bans.column_int(2))},
                                    {"reason", bans.column_text(3)},
                                    {"active", bans.column_int(4) != 0}});
    }
    auto mutes = db_->prepare("SELECT created_at, expires_at, player_reason FROM account_mute WHERE account_id = ?1 ORDER BY id");
    mutes.bind(1, account_id);
    while (mutes.step()) {
        out["sanctions"].push_back({{"kind", "mute"},
                                    {"created_at", mutes.column_int(0)},
                                    {"expires_at", mutes.column_int(1)},
                                    {"reason", mutes.column_text(2)}});
    }
    // Characters live in each realm's characters database: system 02 exports them.
    out["characters"] = "exported per realm by the worldserver";
    return out;
}

AuthService::Reply AuthService::admin_export(const std::string& bearer, std::int64_t account_id) {
    const auto admin = account_for_token(bearer);
    if (!admin) return unauthorized();
    std::lock_guard lock(mutex_);
    const auto t = now();
    const bool allowed = store::permissions(*db_, *admin, store::kAllRealms).contains("account.export");
    store::log_gm_action(*db_, {static_cast<std::int64_t>(*admin), store::kAllRealms, "account.export", account_id, 0, allowed, "admin export"}, t);
    if (!allowed) return {403, {{"error", "FORBIDDEN"}}};
    auto data = export_account(account_id);
    if (data.is_null()) return {404, {{"error", "NOT_FOUND"}}};
    db_->prepare("UPDATE data_export_request SET fulfilled_at = ?1, fulfilled_by = ?2 WHERE account_id = ?3 AND fulfilled_at IS NULL")
        .bind(1, t)
        .bind(2, static_cast<std::int64_t>(*admin))
        .bind(3, account_id)
        .run();
    return {200, data};
}

// ------------------------------------------------------------ recovery ---

AuthService::Reply AuthService::recovery_request(const json& request) {
    constexpr const char* op = "recovery_request";
    const auto raw = string_field(request, "email", 320);
    const auto email = raw ? normalize_email(*raw) : std::nullopt;
    // R43: the answer is always the same, whether the account exists or not.
    const auto same_answer = account_result(op, "ACCOUNT_OK");
    log::info("auth.recovery_requested", {{"result", "ACCOUNT_OK"}});
    if (!email) return same_answer;

    std::lock_guard lock(mutex_);
    const auto t = now();
    db::Transaction tx(*db_);  // before reading, as in realm_ticket
    auto acc = db_->prepare("SELECT id FROM account WHERE email = ?1");
    acc.bind(1, *email);
    if (!acc.step()) return same_answer;
    const auto account_id = acc.column_int(0);

    auto recent = db_->prepare("SELECT COUNT(*) FROM account_recovery WHERE account_id = ?1 AND created_at > ?2");
    recent.bind(1, account_id).bind(2, t - 3600);
    recent.step();
    if (static_cast<std::size_t>(recent.column_int(0)) >= settings_.recovery_requests_per_hour) {
        log::debug("auth.recovery_rate_limited", {{"account_id", account_id}});
        return same_answer;
    }

    const auto code = new_recovery_code();
    // Only the newest code is valid.
    db_->prepare("UPDATE account_recovery SET used_at = ?2 WHERE account_id = ?1 AND used_at IS NULL").bind(1, account_id).bind(2, t).run();
    db_->prepare("INSERT INTO account_recovery (account_id, code_hash, created_at, expires_at) VALUES (?1, ?2, ?3, ?4)")
        .bind(1, account_id)
        .bind(2, keyed_digest(settings_.hash_key, "recovery:" + code))
        .bind(3, t)
        .bind(4, t + settings_.recovery_code_seconds)
        .run();
    tx.commit();
    // There is no email provider yet (S8): the code goes to the debug log
    // only, never to info, so production logs never contain it.
    log::debug("auth.recovery_code", {{"account_id", account_id}, {"code", code}});
    return same_answer;
}

AuthService::Reply AuthService::recovery_confirm(const json& request) {
    constexpr const char* op = "recovery_confirm";
    const auto raw = string_field(request, "email", 320);
    const auto code = string_field(request, "code", 16);
    const auto wanted = string_field(request, "new_password", kMaxPasswordLength + 1);
    if (!raw || !code || !wanted) return bad_request("email, code, new_password");
    const auto email = normalize_email(*raw);
    if (!email) return account_result(op, "ACCOUNT_INVALID_CODE");

    std::int64_t account_id = 0;
    std::int64_t recovery_id = 0;
    std::string username;
    {
        std::lock_guard lock(mutex_);
        const auto t = now();
        db::Transaction tx(*db_);  // before reading: a wrong attempt has to be counted
        auto row = db_->prepare(
            "SELECT r.id, r.code_hash, a.id, a.username FROM account a JOIN account_recovery r ON r.account_id = a.id"
            " WHERE a.email = ?1 AND r.used_at IS NULL AND r.expires_at > ?2 AND r.attempts < ?3"
            " ORDER BY r.id DESC LIMIT 1");
        row.bind(1, *email).bind(2, t).bind(3, settings_.recovery_max_attempts);
        if (!row.step()) return account_result(op, "ACCOUNT_INVALID_CODE");
        recovery_id = row.column_int(0);
        const auto expected = crypto::from_hex(row.column_text(1)).value_or(crypto::Bytes{});
        account_id = row.column_int(2);
        username = row.column_text(3);
        const auto given = crypto::from_hex(keyed_digest(settings_.hash_key, "recovery:" + upper(*code))).value_or(crypto::Bytes{});
        if (!crypto::equal_constant_time(expected, given)) {
            // R43: 5 wrong attempts void the code.
            db_->prepare("UPDATE account_recovery SET attempts = attempts + 1 WHERE id = ?1").bind(1, recovery_id).run();
            tx.commit();
            return account_result(op, "ACCOUNT_INVALID_CODE");
        }
    }
    if (!acceptable_password(*wanted, username, settings_.common_passwords)) return account_result(op, "ACCOUNT_WEAK_PASSWORD");
    std::string hash;
    {
        auto slot = gate_.try_enter();
        if (!slot) return account_result(op, "ACCOUNT_SERVER_BUSY");
        hash = hash_password(*wanted);
    }
    int closed = 0;
    {
        std::lock_guard lock(mutex_);
        const auto t = now();
        db::Transaction tx(*db_);
        db_->prepare("UPDATE account_recovery SET used_at = ?1 WHERE id = ?2").bind(1, t).bind(2, recovery_id).run();
        db_->prepare("UPDATE account SET password_hash = ?1, password_changed_at = ?2 WHERE id = ?3")
            .bind(1, hash)
            .bind(2, t)
            .bind(3, account_id)
            .run();
        closed = store::revoke_sessions(*db_, account_id);  // R44: every session and ticket
        tx.commit();
    }
    log::info("auth.password_changed", {{"account_id", account_id}, {"via", "recovery"}, {"sessions_closed", closed}});
    return account_result(op, "ACCOUNT_OK");
}

// --------------------------------------------------------- maintenance ---

void AuthService::run_maintenance() {
    const auto t = now();
    limiter_.prune(t);
    std::lock_guard lock(mutex_);
    const int expired = store::expire_sanctions(*db_, t);
    if (expired > 0) log::info("auth.sanctions_expired", {{"count", expired}});
    db_->prepare("DELETE FROM auth_session WHERE expires_at < ?1").bind(1, t).run();
    db_->prepare("DELETE FROM realm_ticket WHERE expires_at < ?1").bind(1, t - 3600).run();
    db_->prepare("DELETE FROM account_registration WHERE created_at < ?1").bind(1, t - 24 * 3600).run();

    std::vector<std::int64_t> due;
    auto stmt = db_->prepare("SELECT id FROM account WHERE delete_requested_at IS NOT NULL AND delete_requested_at <= ?1");
    stmt.bind(1, t - settings_.delete_grace_seconds);
    while (stmt.step()) due.push_back(stmt.column_int(0));
    for (const auto id : due) execute_deletion(id);
}

}  // namespace tf::auth
