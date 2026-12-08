// Queries on the auth database shared by the authserver and the worldserver
// (system s01_accounts): bans, suspensions, mutes, access levels, permissions
// and the GM audit (docs/sistemas/01-cuentas-y-acceso.md, R14, R31-R39).
//
// Plain functions over one db::Database: the caller decides the thread (the
// authserver under its lock, the worldserver on its auth DbWorker).
#pragma once

#include "common/db/database.hpp"

#include <cstdint>
#include <optional>
#include <set>
#include <string>
#include <string_view>

namespace tf::auth::store {

constexpr std::int32_t kAllRealms = -1;

// Same values as the kind column of account_ban.
enum class BanKind : std::uint8_t { suspension = 1, ban = 2 };

struct ActiveBan {
    BanKind kind = BanKind::ban;
    std::int64_t expires_at = 0;  // 0 = permanent
    std::string player_reason;    // never the internal note
};

// Active ban or suspension of an account (a ban wins over a suspension).
// Expired ones do not count even before the periodic check deactivates them.
std::optional<ActiveBan> active_ban(db::Database& db, std::int64_t account_id, std::int64_t now);
bool email_banned(db::Database& db, const std::string& email_hash, std::int64_t now);  // R41
bool ip_banned(db::Database& db, const std::string& ip_hash, std::int64_t now);        // R34
std::int64_t muted_until(db::Database& db, std::int64_t account_id, std::int64_t now);  // 0 = not muted

struct BanRequest {
    std::int64_t account_id = 0;
    BanKind kind = BanKind::suspension;
    std::int64_t expires_at = 0;  // 0 = permanent
    std::int64_t issued_by = 0;   // 0 = console
    std::string player_reason;
    std::string internal_note;
};
// Copies the account's email digest into the ban (R41). Returns the ban id.
std::int64_t add_ban(db::Database& db, const BanRequest& request, std::int64_t now);
// Lifts every active ban and suspension early, keeping who and when (R33). Rows lifted.
int lift_bans(db::Database& db, std::int64_t account_id, std::int64_t lifted_by, std::int64_t now);
void add_ip_ban(db::Database& db, const std::string& ip_hash, std::int64_t expires_at, std::int64_t issued_by,
                const std::string& internal_note, std::int64_t now);
std::int64_t add_mute(db::Database& db, std::int64_t account_id, std::int64_t expires_at, std::int64_t issued_by,
                      const std::string& player_reason, std::int64_t now);
// R33: deactivates suspensions, bans with an end date, mutes and IP bans that
// already expired. Returns how many rows changed.
int expire_sanctions(db::Database& db, std::int64_t now);

// R10, R32, R44: closes every authserver session and unused realm ticket.
int revoke_sessions(db::Database& db, std::int64_t account_id, const std::string& keep_token_hash = {});

// R36: level in this realm (rows for the realm or -1; the highest wins),
// falling back to account.access_level. 0 if the account does not exist.
std::uint8_t access_level(db::Database& db, std::int64_t account_id, std::int32_t realm_id);
void set_access_level(db::Database& db, std::int64_t account_id, std::int32_t realm_id, std::uint8_t level,
                      std::int64_t granted_by, std::int64_t now);

// R37: the permissions of the level (and every lower level) plus the
// per-account exceptions of this realm or -1. A denial always wins.
std::set<std::string> permissions(db::Database& db, std::int64_t account_id, std::int32_t realm_id);
void set_permission_override(db::Database& db, std::int64_t account_id, std::int32_t realm_id,
                             std::string_view permission, bool granted, std::int64_t set_by, std::int64_t now);

// R39: one row per privileged action, allowed or denied. detail has no personal data.
struct GmAction {
    std::int64_t actor_account_id = 0;  // 0 = console, -1 = system
    std::int32_t realm_id = kAllRealms;
    std::string permission;
    std::int64_t target_account_id = 0;  // 0 = none
    std::uint64_t target_character_guid = 0;
    bool allowed = false;
    std::string detail;
};
void log_gm_action(db::Database& db, const GmAction& action, std::int64_t now);

}  // namespace tf::auth::store
