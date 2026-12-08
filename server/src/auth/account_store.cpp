#include "auth/account_store.hpp"

#include "common/log.hpp"
#include "common/metrics.hpp"

namespace tf::auth::store {

std::optional<ActiveBan> active_ban(db::Database& db, std::int64_t account_id, std::int64_t now) {
    // kind DESC: a ban (2) is reported before a suspension (1); among
    // suspensions, the one that ends last.
    auto stmt = db.prepare(
        "SELECT kind, COALESCE(expires_at, 0), player_reason FROM account_ban"
        " WHERE account_id = ?1 AND active = 1 AND (expires_at IS NULL OR expires_at > ?2)"
        " ORDER BY kind DESC, expires_at IS NULL DESC, expires_at DESC LIMIT 1");
    stmt.bind(1, account_id).bind(2, now);
    if (!stmt.step()) return std::nullopt;
    return ActiveBan{static_cast<BanKind>(stmt.column_int(0)), stmt.column_int(1), stmt.column_text(2)};
}

bool email_banned(db::Database& db, const std::string& email_hash, std::int64_t now) {
    auto stmt = db.prepare(
        "SELECT 1 FROM account_ban WHERE email_hash = ?1 AND active = 1 AND (expires_at IS NULL OR expires_at > ?2)");
    stmt.bind(1, email_hash).bind(2, now);
    return stmt.step();
}

bool ip_banned(db::Database& db, const std::string& ip_hash, std::int64_t now) {
    auto stmt = db.prepare("SELECT 1 FROM ip_ban WHERE ip_hash = ?1 AND (expires_at IS NULL OR expires_at > ?2)");
    stmt.bind(1, ip_hash).bind(2, now);
    return stmt.step();
}

std::int64_t muted_until(db::Database& db, std::int64_t account_id, std::int64_t now) {
    auto stmt = db.prepare(
        "SELECT MAX(expires_at) FROM account_mute WHERE account_id = ?1 AND active = 1 AND expires_at > ?2");
    stmt.bind(1, account_id).bind(2, now);
    if (!stmt.step() || stmt.column_is_null(0)) return 0;
    return stmt.column_int(0);
}

std::int64_t add_ban(db::Database& db, const BanRequest& request, std::int64_t now) {
    auto stmt = db.prepare(
        "INSERT INTO account_ban (account_id, email_hash, kind, created_at, expires_at, issued_by, player_reason, internal_note)"
        " SELECT ?1, email_hash, ?2, ?3, ?4, ?5, ?6, ?7 FROM account WHERE id = ?1");
    stmt.bind(1, request.account_id)
        .bind(2, static_cast<int>(request.kind))
        .bind(3, now)
        .bind(5, request.issued_by)
        .bind(6, request.player_reason)
        .bind(7, request.internal_note);
    if (request.expires_at == 0) {
        stmt.bind_null(4);
    } else {
        stmt.bind(4, request.expires_at);
    }
    stmt.run();
    if (db.changes() == 0) return 0;
    metrics().increment(request.kind == BanKind::ban ? "account_bans.ban" : "account_bans.suspension");
    return db.last_insert_id();
}

int lift_bans(db::Database& db, std::int64_t account_id, std::int64_t lifted_by, std::int64_t now) {
    db.prepare("UPDATE account_ban SET active = 0, lifted_by = ?2, lifted_at = ?3 WHERE account_id = ?1 AND active = 1")
        .bind(1, account_id)
        .bind(2, lifted_by)
        .bind(3, now)
        .run();
    return db.changes();
}

void add_ip_ban(db::Database& db, const std::string& ip_hash, std::int64_t expires_at, std::int64_t issued_by,
                const std::string& internal_note, std::int64_t now) {
    auto stmt = db.prepare(
        "INSERT INTO ip_ban (ip_hash, created_at, expires_at, issued_by, internal_note) VALUES (?1, ?2, ?3, ?4, ?5)"
        " ON CONFLICT(ip_hash) DO UPDATE SET created_at = ?2, expires_at = ?3, issued_by = ?4, internal_note = ?5");
    stmt.bind(1, ip_hash).bind(2, now).bind(4, issued_by).bind(5, internal_note);
    if (expires_at == 0) {
        stmt.bind_null(3);
    } else {
        stmt.bind(3, expires_at);
    }
    stmt.run();
}

std::int64_t add_mute(db::Database& db, std::int64_t account_id, std::int64_t expires_at, std::int64_t issued_by,
                      const std::string& player_reason, std::int64_t now) {
    db.prepare(
          "INSERT INTO account_mute (account_id, created_at, expires_at, issued_by, player_reason)"
          " VALUES (?1, ?2, ?3, ?4, ?5)")
        .bind(1, account_id)
        .bind(2, now)
        .bind(3, expires_at)
        .bind(4, issued_by)
        .bind(5, player_reason)
        .run();
    return db.last_insert_id();
}

int expire_sanctions(db::Database& db, std::int64_t now) {
    int changed = 0;
    db.prepare("UPDATE account_ban SET active = 0 WHERE active = 1 AND expires_at IS NOT NULL AND expires_at <= ?1")
        .bind(1, now)
        .run();
    changed += db.changes();
    db.prepare("UPDATE account_mute SET active = 0 WHERE active = 1 AND expires_at <= ?1").bind(1, now).run();
    changed += db.changes();
    db.prepare("DELETE FROM ip_ban WHERE expires_at IS NOT NULL AND expires_at <= ?1").bind(1, now).run();
    changed += db.changes();
    return changed;
}

int revoke_sessions(db::Database& db, std::int64_t account_id, const std::string& keep_token_hash) {
    db.prepare("DELETE FROM auth_session WHERE account_id = ?1 AND token_hash <> ?2")
        .bind(1, account_id)
        .bind(2, keep_token_hash)
        .run();
    const int sessions = db.changes();
    db.prepare("DELETE FROM realm_ticket WHERE account_id = ?1 AND used_at IS NULL").bind(1, account_id).run();
    return sessions;
}

std::uint8_t access_level(db::Database& db, std::int64_t account_id, std::int32_t realm_id) {
    auto stmt = db.prepare(
        "SELECT COALESCE((SELECT MAX(access_level) FROM account_access"
        "                 WHERE account_id = a.id AND realm_id IN (-1, ?2)), a.access_level)"
        " FROM account a WHERE a.id = ?1");
    stmt.bind(1, account_id).bind(2, realm_id);
    if (!stmt.step()) return 0;
    return static_cast<std::uint8_t>(stmt.column_int(0));
}

void set_access_level(db::Database& db, std::int64_t account_id, std::int32_t realm_id, std::uint8_t level,
                      std::int64_t granted_by, std::int64_t now) {
    db.prepare(
          "INSERT INTO account_access (account_id, realm_id, access_level, granted_by, granted_at) VALUES (?1, ?2, ?3, ?4, ?5)"
          " ON CONFLICT(account_id, realm_id) DO UPDATE SET access_level = ?3, granted_by = ?4, granted_at = ?5")
        .bind(1, account_id)
        .bind(2, realm_id)
        .bind(3, static_cast<int>(level))
        .bind(4, granted_by)
        .bind(5, now)
        .run();
}

std::set<std::string> permissions(db::Database& db, std::int64_t account_id, std::int32_t realm_id) {
    std::set<std::string> result;
    const auto level = access_level(db, account_id, realm_id);
    auto defaults = db.prepare(
        "SELECT DISTINCT p.name FROM access_level_permission l JOIN access_permission p ON p.id = l.permission_id"
        " WHERE l.access_level <= ?1");
    defaults.bind(1, static_cast<int>(level));
    while (defaults.step()) result.insert(defaults.column_text(0));

    // Grants first, then denials: a denial wins even if another row grants.
    auto overrides = db.prepare(
        "SELECT p.name, o.granted FROM account_permission_override o JOIN access_permission p ON p.id = o.permission_id"
        " WHERE o.account_id = ?1 AND o.realm_id IN (-1, ?2) ORDER BY o.granted DESC");
    overrides.bind(1, account_id).bind(2, realm_id);
    while (overrides.step()) {
        if (overrides.column_int(1) != 0) {
            result.insert(overrides.column_text(0));
        } else {
            result.erase(overrides.column_text(0));
        }
    }
    return result;
}

void set_permission_override(db::Database& db, std::int64_t account_id, std::int32_t realm_id,
                             std::string_view permission, bool granted, std::int64_t set_by, std::int64_t now) {
    db.prepare(
          "INSERT INTO account_permission_override (account_id, realm_id, permission_id, granted, set_by, set_at)"
          " SELECT ?1, ?2, id, ?4, ?5, ?6 FROM access_permission WHERE name = ?3"
          " ON CONFLICT(account_id, realm_id, permission_id) DO UPDATE SET granted = ?4, set_by = ?5, set_at = ?6")
        .bind(1, account_id)
        .bind(2, realm_id)
        .bind(3, permission)
        .bind(4, granted ? 1 : 0)
        .bind(5, set_by)
        .bind(6, now)
        .run();
}

void log_gm_action(db::Database& db, const GmAction& action, std::int64_t now) {
    auto stmt = db.prepare(
        "INSERT INTO gm_action_log (actor_account_id, realm_id, permission, target_account_id, target_character_guid,"
        " allowed, created_at, detail) VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7, ?8)");
    stmt.bind(1, action.actor_account_id).bind(2, action.realm_id).bind(3, action.permission);
    if (action.target_account_id) {
        stmt.bind(4, action.target_account_id);
    } else {
        stmt.bind_null(4);
    }
    if (action.target_character_guid) {
        stmt.bind(5, static_cast<std::int64_t>(action.target_character_guid));
    } else {
        stmt.bind_null(5);
    }
    stmt.bind(6, action.allowed ? 1 : 0).bind(7, now).bind(8, action.detail).run();
    metrics().increment(std::string("gm_actions.") + action.permission + (action.allowed ? ".allowed" : ".denied"));
    log::info("gm.action", {{"actor_account_id", action.actor_account_id},
                            {"permission", action.permission},
                            {"target_account_id", action.target_account_id},
                            {"allowed", action.allowed}});
}

}  // namespace tf::auth::store
