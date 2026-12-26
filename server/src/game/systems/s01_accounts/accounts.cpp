#include "game/systems/s01_accounts/accounts.hpp"

#include "auth/account_store.hpp"
#include "common/log.hpp"
#include "common/metrics.hpp"
#include "game/core/game_events.hpp"
#include "game/world.hpp"

#include <algorithm>
#include <memory>

namespace tf::accounts {

namespace store = auth::store;

namespace {

constexpr std::uint8_t kAdministrator = 3;
constexpr std::uint8_t kConsoleLevel = 0xFF;  // above every account

const char* permission_for(SanctionKind kind) {
    switch (kind) {
        case SanctionKind::mute: return "account.mute";
        case SanctionKind::suspension: return "account.suspend";
        case SanctionKind::ban: return "account.ban";
        case SanctionKind::ip_ban: return "ip.ban";
    }
    return "unknown";
}

// R31, R35: suspension 1 hour to 90 days, mute 1 minute to 30 days, ban
// permanent (a temporary ban is a suspension), IP ban any time or permanent.
bool valid_duration(SanctionKind kind, std::int64_t seconds) {
    constexpr std::int64_t kDay = 24 * 3600;
    switch (kind) {
        case SanctionKind::mute: return seconds >= 60 && seconds <= 30 * kDay;
        case SanctionKind::suspension: return seconds >= 3600 && seconds <= 90 * kDay;
        case SanctionKind::ban: return seconds == 0;
        case SanctionKind::ip_ban: return seconds >= 0;
    }
    return false;
}

}  // namespace

AccountService::AccountService(World& world, AccountsSettings settings) : world_(world), settings_(settings) {}

// ------------------------------------------------------------ IAuthGate ---

AuthGateResult AccountService::check_account(db::Database& db, std::uint32_t account_id, std::uint32_t realm_id) {
    AuthGateResult out;
    const auto now = db::unix_now();
    if (const auto ban = store::active_ban(db, account_id, now)) {
        out.result = ban->kind == store::BanKind::ban ? AuthResult::AUTH_BANNED : AuthResult::AUTH_SUSPENDED;
        return out;
    }
    const auto realm = static_cast<std::int32_t>(realm_id);
    out.access_level = store::access_level(db, account_id, realm);
    auto required = db.prepare("SELECT allowed_access_level FROM realmlist WHERE id = ?1");
    required.bind(1, realm_id);
    if (required.step() && required.column_int(0) > out.access_level) {
        out.result = AuthResult::AUTH_UNAVAILABLE;  // closed realm (tests, maintenance)
        return out;
    }
    const auto permissions = store::permissions(db, account_id, realm);
    out.permissions.assign(permissions.begin(), permissions.end());
    out.muted_until = store::muted_until(db, account_id, now);
    return out;
}

void AccountService::on_authenticated(Session& session, const AuthGateResult& result) {
    const auto account_id = session.account_id();
    waiting_auth_.erase(session.id());

    // R29: one session per account; the newest wins, like WoW. The old one
    // is told why and disconnected; when the transport removes it, the
    // SessionClosed event lets the characters system save and remove its
    // character.
    auto& sessions = sessions_by_account_[account_id];
    for (const auto old_id : sessions) {
        Session* old = world_.find_session(old_id);
        if (!old || old->close_requested()) continue;
        metrics().increment("world_duplicate_login_total");
        log::info("world.duplicate_login", {{"account_id", account_id}, {"old_session", old_id}, {"new_session", session.id()}});
        close_session(*old, SessionCloseReason::DUPLICATE_LOGIN);
    }
    sessions.push_back(session.id());
    account_by_session_[session.id()] = account_id;

    auto& cached = cache_[account_id];
    cached.access_level = result.access_level;
    cached.permissions = {result.permissions.begin(), result.permissions.end()};
    cached.muted_until = result.muted_until;
}

// ------------------------------------------------------------- sessions ---

void AccountService::on_session_opened(std::uint64_t session_id) { waiting_auth_[session_id] = world_.now_ms(); }

void AccountService::on_session_closed(std::uint64_t session_id) {
    waiting_auth_.erase(session_id);
    auto it = account_by_session_.find(session_id);
    if (it == account_by_session_.end()) return;
    const auto account_id = it->second;
    account_by_session_.erase(it);
    auto& sessions = sessions_by_account_[account_id];
    std::erase(sessions, session_id);
    if (sessions.empty()) {
        sessions_by_account_.erase(account_id);
        cache_.erase(account_id);
    }
}

void AccountService::close_session(Session& session, SessionCloseReason reason) {
    ByteBuffer payload;
    payload.write_u8(static_cast<std::uint8_t>(reason));
    session.send({Opcode::SMSG_SESSION_CLOSED, std::move(payload)});
    session.request_close();
    metrics().increment("world_session_closed_total." + std::to_string(static_cast<int>(reason)));
    log::info("world.session_closed", {{"account_id", session.account_id()}, {"reason", static_cast<int>(reason)}});
}

void AccountService::kick_account(std::uint32_t account_id, SessionCloseReason reason) {
    auto it = sessions_by_account_.find(account_id);
    if (it == sessions_by_account_.end()) return;
    for (const auto id : it->second) {
        if (Session* session = world_.find_session(id); session && !session->close_requested()) close_session(*session, reason);
    }
}

void AccountService::update(std::chrono::milliseconds elapsed) {
    // R25: a connection that does not send CMSG_AUTH_SESSION in time is closed.
    const auto now = world_.now_ms();
    for (auto it = waiting_auth_.begin(); it != waiting_auth_.end();) {
        Session* session = world_.find_session(it->first);
        if (!session || session->state() != SessionState::unauthenticated) {
            it = waiting_auth_.erase(it);
            continue;
        }
        if (now - it->second >= static_cast<std::uint64_t>(settings_.auth_timeout.count())) {
            metrics().increment("world.auth_timeout");
            close_session(*session, SessionCloseReason::IDLE);
            it = waiting_auth_.erase(it);
            continue;
        }
        ++it;
    }

    // R33: expired suspensions and mutes deactivate themselves.
    since_sanction_check_ += elapsed;
    if (since_sanction_check_ >= settings_.sanction_check) {
        since_sanction_check_ = {};
        world_.auth_db().post([](db::Database& db) {
            const int changed = store::expire_sanctions(db, db::unix_now());
            if (changed > 0) log::info("world.sanctions_expired", {{"count", changed}});
        });
    }
}

// ------------------------------------------------------------ IAccounts ---

std::uint8_t AccountService::access_level(std::uint32_t account_id) const {
    auto it = cache_.find(account_id);
    return it == cache_.end() ? 0 : it->second.access_level;
}

bool AccountService::has_permission(std::uint32_t account_id, std::string_view permission) const {
    auto it = cache_.find(account_id);
    return it != cache_.end() && it->second.permissions.contains(permission);
}

bool AccountService::is_muted(std::uint32_t account_id) const {
    auto it = cache_.find(account_id);
    return it != cache_.end() && it->second.muted_until > db::unix_now();
}

std::int64_t AccountService::muted_until(std::uint32_t account_id) const {
    auto it = cache_.find(account_id);
    return it != cache_.end() && it->second.muted_until > db::unix_now() ? it->second.muted_until : 0;
}

void AccountService::deny(std::uint32_t actor, const char* permission, std::uint32_t target, const SanctionCallback& done) {
    log_gm_action(actor, permission, target, 0, false, "denied");
    if (done) done(SanctionResult::denied);
}

void AccountService::log_gm_action(std::uint32_t actor_account_id, std::string_view permission, std::uint32_t target_account_id,
                                   std::uint64_t target_character_guid, bool allowed, std::string_view detail) {
    store::GmAction action{actor_account_id,           static_cast<std::int32_t>(world_.settings().realm_id),
                           std::string(permission),    target_account_id,
                           target_character_guid,      allowed,
                           std::string(detail)};
    world_.auth_db().post([action](db::Database& db) { store::log_gm_action(db, action, db::unix_now()); });
}

void AccountService::sanction(const SanctionRequest& request, SanctionCallback done) {
    const char* permission = permission_for(request.kind);
    if (!valid_duration(request.kind, request.duration_seconds)) {
        if (done) done(SanctionResult::invalid_duration);
        return;
    }
    // R37: the permission is checked on the server, always; the console may do anything.
    const bool console = request.actor_account_id == 0;
    if (!console && !has_permission(request.actor_account_id, permission)) {
        deny(request.actor_account_id, permission, request.target_account_id, done);
        return;
    }
    const std::uint8_t actor_level = console ? kConsoleLevel : access_level(request.actor_account_id);
    const auto realm = static_cast<std::int32_t>(world_.settings().realm_id);
    auto result = std::make_shared<SanctionResult>(SanctionResult::error);
    auto expires = std::make_shared<std::int64_t>(0);

    world_.auth_db().post(
        [request, permission, actor_level, realm, result, expires](db::Database& db) {
            const auto now = db::unix_now();
            db::Transaction tx(db);  // before reading: the authserver writes in this file too
            auto exists = db.prepare("SELECT last_ip_hash FROM account WHERE id = ?1");
            exists.bind(1, request.target_account_id);
            if (!exists.step()) {
                *result = SanctionResult::unknown_account;
                return;
            }
            const std::string last_ip = exists.column_is_null(0) ? std::string() : exists.column_text(0);
            store::GmAction audit{request.actor_account_id, realm, permission, request.target_account_id, 0, false, ""};
            // Nobody sanctions an account of their own level or higher (L5 of the ODD document).
            if (store::access_level(db, request.target_account_id, realm) >= actor_level) {
                *result = SanctionResult::denied;
                audit.detail = "target level";
                store::log_gm_action(db, audit, now);
                tx.commit();
                return;
            }
            *expires = request.duration_seconds == 0 ? 0 : now + request.duration_seconds;
            switch (request.kind) {
                case SanctionKind::mute:
                    store::add_mute(db, request.target_account_id, *expires, request.actor_account_id, request.player_reason, now);
                    break;
                case SanctionKind::suspension:
                case SanctionKind::ban:
                    store::add_ban(db,
                                   {request.target_account_id,
                                    request.kind == SanctionKind::ban ? store::BanKind::ban : store::BanKind::suspension, *expires,
                                    request.actor_account_id, request.player_reason, request.internal_note},
                                   now);
                    store::revoke_sessions(db, request.target_account_id);  // R32: its tickets too
                    break;
                case SanctionKind::ip_ban:
                    if (last_ip.empty()) {
                        *result = SanctionResult::error;  // the account never logged in: no IP digest
                        return;
                    }
                    store::add_ip_ban(db, last_ip, *expires, request.actor_account_id, request.internal_note, now);
                    break;
            }
            audit.allowed = true;
            audit.detail = "duration_s=" + std::to_string(request.duration_seconds);
            store::log_gm_action(db, audit, now);
            tx.commit();
            *result = SanctionResult::ok;
        },
        [this, request, result, expires, done] {
            if (*result == SanctionResult::ok) {
                switch (request.kind) {
                    case SanctionKind::ban: kick_account(request.target_account_id, SessionCloseReason::BANNED); break;
                    case SanctionKind::suspension: kick_account(request.target_account_id, SessionCloseReason::SUSPENDED); break;
                    case SanctionKind::mute:
                        if (auto it = cache_.find(request.target_account_id); it != cache_.end()) {
                            it->second.muted_until = std::max(it->second.muted_until, *expires);
                        }
                        break;
                    case SanctionKind::ip_ban: break;
                }
                world_.events().publish(AccountSanctioned{request.target_account_id, static_cast<std::uint8_t>(request.kind)});
            }
            if (done) done(*result);
        });
}

// .desilenciar (19): ends the active mutes early. Same rules as muting:
// permission account.mute and a target of a lower level; always audited.
void AccountService::lift_mute(std::uint32_t actor, std::uint32_t target, SanctionCallback done) {
    constexpr const char* permission = "account.mute";
    const bool console = actor == 0;
    if (!console && !has_permission(actor, permission)) {
        deny(actor, permission, target, done);
        return;
    }
    const std::uint8_t actor_level = console ? kConsoleLevel : access_level(actor);
    const auto realm = static_cast<std::int32_t>(world_.settings().realm_id);
    auto result = std::make_shared<SanctionResult>(SanctionResult::error);
    world_.auth_db().post(
        [actor, target, actor_level, realm, result](db::Database& db) {
            const auto now = db::unix_now();
            store::GmAction audit{actor, realm, permission, target, 0, false, "lift_mute"};
            if (store::access_level(db, target, realm) >= actor_level) {
                *result = SanctionResult::denied;
                store::log_gm_action(db, audit, now);
                return;
            }
            db::Transaction tx(db);
            db.prepare("UPDATE account_mute SET active = 0 WHERE account_id = ?1 AND active = 1").bind(1, target).run();
            audit.allowed = true;
            audit.detail = "lift_mute lifted=" + std::to_string(db.changes());
            store::log_gm_action(db, audit, now);
            tx.commit();
            *result = SanctionResult::ok;
        },
        [this, target, result, done] {
            if (*result == SanctionResult::ok) {
                if (auto it = cache_.find(target); it != cache_.end()) it->second.muted_until = 0;
            }
            if (done) done(*result);
        });
}

void AccountService::lift_sanctions(std::uint32_t actor, std::uint32_t target, SanctionCallback done) {
    constexpr const char* permission = "account.unban";
    if (actor != 0 && !has_permission(actor, permission)) {
        deny(actor, permission, target, done);
        return;
    }
    const auto realm = static_cast<std::int32_t>(world_.settings().realm_id);
    auto result = std::make_shared<SanctionResult>(SanctionResult::error);
    world_.auth_db().post(
        [actor, target, realm, result](db::Database& db) {
            const auto now = db::unix_now();
            const int lifted = store::lift_bans(db, target, actor, now);
            store::log_gm_action(db, {actor, realm, permission, target, 0, true, "lifted=" + std::to_string(lifted)}, now);
            *result = SanctionResult::ok;
        },
        [result, done] {
            if (done) done(*result);
        });
}

void AccountService::set_access_level(std::uint32_t actor, std::uint32_t target, std::int32_t realm_id, std::uint8_t level,
                                      SanctionCallback done) {
    constexpr const char* permission = "access.grant";
    const bool console = actor == 0;
    const std::uint8_t actor_level = console ? kConsoleLevel : access_level(actor);
    // R38: only an administrator changes levels, never their own, and always
    // to a level below theirs (the console can grant up to administrator).
    const bool allowed = console ? level <= kAdministrator
                                 : actor_level >= kAdministrator && has_permission(actor, permission) && actor != target &&
                                       level < actor_level;
    if (!allowed) {
        deny(actor, permission, target, done);
        return;
    }
    const auto realm = static_cast<std::int32_t>(world_.settings().realm_id);
    auto result = std::make_shared<SanctionResult>(SanctionResult::error);
    world_.auth_db().post(
        [actor, target, realm_id, level, actor_level, realm, result](db::Database& db) {
            const auto now = db::unix_now();
            db::Transaction tx(db);  // before reading: the authserver writes in this file too
            auto exists = db.prepare("SELECT 1 FROM account WHERE id = ?1");
            exists.bind(1, target);
            if (!exists.step()) {
                *result = SanctionResult::unknown_account;
                return;
            }
            store::GmAction audit{actor, realm, permission, target, 0, false, "level=" + std::to_string(level)};
            if (store::access_level(db, target, realm_id) >= actor_level) {  // no demoting a peer
                *result = SanctionResult::denied;
                store::log_gm_action(db, audit, now);
                tx.commit();
                return;
            }
            store::set_access_level(db, target, realm_id, level, actor, now);
            audit.allowed = true;
            store::log_gm_action(db, audit, now);
            tx.commit();
            *result = SanctionResult::ok;
        },
        [this, target, realm_id, level, result, done] {
            if (*result == SanctionResult::ok && (realm_id == -1 || realm_id == static_cast<std::int32_t>(world_.settings().realm_id))) {
                // Permissions are reloaded at the next login; the level is updated now.
                if (auto it = cache_.find(target); it != cache_.end()) it->second.access_level = level;
            }
            if (done) done(*result);
        });
}

}  // namespace tf::accounts
