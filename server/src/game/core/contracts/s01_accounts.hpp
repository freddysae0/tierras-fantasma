// Contract of system 01 (docs/sistemas/01-cuentas-y-acceso.md) in the
// worldserver. The owner (systems/s01_accounts) provides both interfaces in
// install(); without it the core accepts any valid ticket, as before.
// Adding a method is fine (implement it in the owner, fake it in tests);
// changing or removing one breaks other systems: avoid it.
#pragma once

#include "common/db/database.hpp"
#include "common/opcodes.hpp"

#include <cstdint>
#include <functional>
#include <string>
#include <string_view>
#include <vector>

namespace tf {

class Session;

// --- IAuthGate: the hook the core consults in CMSG_AUTH_SESSION -------------

struct AuthGateResult {
    AuthResult result = AuthResult::AUTH_OK;
    std::uint8_t access_level = 0;         // level in this realm (R36)
    std::vector<std::string> permissions;  // R37, already with the account's exceptions
    std::int64_t muted_until = 0;          // unix seconds, 0 = not muted (R35)
};

class IAuthGate {
public:
    virtual ~IAuthGate() = default;
    // Runs on the auth DB worker thread, right after the ticket was consumed
    // (R26: ban and suspension, then the realm's minimum level). It may only
    // use `auth_db`, never the world.
    virtual AuthGateResult check_account(db::Database& auth_db, std::uint32_t account_id, std::uint32_t realm_id) = 0;
    // World thread, when the result is AUTH_OK and before SMSG_AUTH_RESPONSE
    // is sent: one session per account (R29) and the permission cache.
    virtual void on_authenticated(Session& session, const AuthGateResult& result) = 0;
};

// --- IAccounts: what other systems (19 GM and moderation, 14 chat) call ------

enum class SanctionKind : std::uint8_t { mute = 0, suspension = 1, ban = 2, ip_ban = 3 };

enum class SanctionResult : std::uint8_t {
    ok = 0,
    denied,            // missing permission, or the target's level is not lower (logged in gm_action_log)
    invalid_duration,  // suspension 1 h-90 d, mute 1 min-30 d, ban permanent (0)
    unknown_account,
    error,
};

struct SanctionRequest {
    std::uint32_t actor_account_id = 0;  // 0 = server console (may do anything)
    std::uint32_t target_account_id = 0;
    SanctionKind kind = SanctionKind::mute;
    std::int64_t duration_seconds = 0;   // 0 = permanent (ban, ip_ban)
    std::string player_reason;           // shown to the player
    std::string internal_note;           // team only, never shown
};

using SanctionCallback = std::function<void(SanctionResult)>;

class IAccounts {
public:
    virtual ~IAccounts() = default;

    // Cached when the account authenticated in this realm (0 / false if it is
    // not online here). The console is not an account: callers handle it.
    virtual std::uint8_t access_level(std::uint32_t account_id) const = 0;
    virtual bool has_permission(std::uint32_t account_id, std::string_view permission) const = 0;
    virtual bool is_muted(std::uint32_t account_id) const = 0;

    // Mute, suspend (R31), ban (R31) or IP-ban (R34, by the digest of the
    // account's last IP). Checks the actor's permission, writes the auth DB,
    // audits it (R39) and, for bans and suspensions, closes the target's
    // sessions with SMSG_SESSION_CLOSED BANNED/SUSPENDED (R32). `done` runs on
    // the world thread.
    virtual void sanction(const SanctionRequest& request, SanctionCallback done) = 0;
    // Lifts bans and suspensions early, keeping who and when (R33). Permission account.unban.
    virtual void lift_sanctions(std::uint32_t actor_account_id, std::uint32_t target_account_id, SanctionCallback done) = 0;
    // R38: only an administrator (or the console), never their own level, and
    // always lower than their own. realm_id -1 = every realm.
    virtual void set_access_level(std::uint32_t actor_account_id, std::uint32_t target_account_id, std::int32_t realm_id,
                                  std::uint8_t level, SanctionCallback done) = 0;
    // Closes every session of the account in this realm (SMSG_SESSION_CLOSED + disconnect).
    virtual void kick_account(std::uint32_t account_id, SessionCloseReason reason) = 0;
    // R39: audit row for an action decided elsewhere (19's commands). No personal data in detail.
    virtual void log_gm_action(std::uint32_t actor_account_id, std::string_view permission, std::uint32_t target_account_id,
                               std::uint64_t target_character_guid, bool allowed, std::string_view detail) = 0;

    // --- Added by system 14 (chat). Not pure so 01 keeps compiling until it
    // overrides them; the defaults mean "no data". ---------------------------
    // Unix seconds when the mute ends (0 = not muted). 14 shows the time left (R28).
    virtual std::int64_t muted_until(std::uint32_t /*account_id*/) const { return 0; }
    // Account flag PROTECTED (minor, decision B3 / 14-chat.md R44): only
    // mutual friends, group and guild may whisper it. False until 01 stores it.
    virtual bool is_protected(std::uint32_t /*account_id*/) const { return false; }

    // Added by 19 (.desilenciar): lifts the account's active mute early (permission
    // account.mute, target level lower). Not pure so 01 keeps compiling until it
    // overrides it; the default answers error.
    virtual void lift_mute(std::uint32_t /*actor_account_id*/, std::uint32_t /*target_account_id*/, SanctionCallback done) {
        if (done) done(SanctionResult::error);
    }
};

}  // namespace tf
