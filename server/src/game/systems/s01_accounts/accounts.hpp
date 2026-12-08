// System 01 in the worldserver (docs/sistemas/01-cuentas-y-acceso.md):
//   - IAuthGate: ban, suspension and realm level when the ticket is checked
//     (R26) and one session per account, the newest wins (R29).
//   - IAccounts: access levels, permissions and mutes of the accounts online,
//     and the sanctions system 19 runs (R31-R39).
//   - Closes connections that do not authenticate in 10 seconds (R25) and
//     deactivates expired sanctions every minute (R33).
#pragma once

#include "game/core/contracts/s01_accounts.hpp"

#include <chrono>
#include <cstdint>
#include <set>
#include <string>
#include <unordered_map>
#include <vector>

namespace tf {

class World;

namespace accounts {

struct AccountsSettings {
    std::chrono::milliseconds auth_timeout{10'000};   // Accounts.AuthTimeoutSeconds (R25)
    std::chrono::milliseconds sanction_check{60'000}; // Accounts.SanctionCheckSeconds (R33)
};

class AccountService final : public IAuthGate, public IAccounts {
public:
    AccountService(World& world, AccountsSettings settings);

    // IAuthGate
    AuthGateResult check_account(db::Database& auth_db, std::uint32_t account_id, std::uint32_t realm_id) override;
    void on_authenticated(Session& session, const AuthGateResult& result) override;

    // IAccounts
    std::uint8_t access_level(std::uint32_t account_id) const override;
    bool has_permission(std::uint32_t account_id, std::string_view permission) const override;
    bool is_muted(std::uint32_t account_id) const override;
    std::int64_t muted_until(std::uint32_t account_id) const override;
    void lift_mute(std::uint32_t actor_account_id, std::uint32_t target_account_id, SanctionCallback done) override;
    void sanction(const SanctionRequest& request, SanctionCallback done) override;
    void lift_sanctions(std::uint32_t actor_account_id, std::uint32_t target_account_id, SanctionCallback done) override;
    void set_access_level(std::uint32_t actor_account_id, std::uint32_t target_account_id, std::int32_t realm_id,
                          std::uint8_t level, SanctionCallback done) override;
    void kick_account(std::uint32_t account_id, SessionCloseReason reason) override;
    void log_gm_action(std::uint32_t actor_account_id, std::string_view permission, std::uint32_t target_account_id,
                       std::uint64_t target_character_guid, bool allowed, std::string_view detail) override;

    // Called by the system.
    void on_session_opened(std::uint64_t session_id);
    void on_session_closed(std::uint64_t session_id);
    void update(std::chrono::milliseconds elapsed);

private:
    struct CachedAccount {
        std::uint8_t access_level = 0;
        std::set<std::string, std::less<>> permissions;
        std::int64_t muted_until = 0;
    };

    void close_session(Session& session, SessionCloseReason reason);
    // Audits a refused action and answers `done` right away.
    void deny(std::uint32_t actor, const char* permission, std::uint32_t target, const SanctionCallback& done);

    World& world_;
    AccountsSettings settings_;
    std::unordered_map<std::uint32_t, std::vector<std::uint64_t>> sessions_by_account_;
    std::unordered_map<std::uint64_t, std::uint32_t> account_by_session_;
    std::unordered_map<std::uint32_t, CachedAccount> cache_;
    std::unordered_map<std::uint64_t, std::uint64_t> waiting_auth_;  // session -> opened at (world ms)
    std::chrono::milliseconds since_sanction_check_{0};
};

}  // namespace accounts
}  // namespace tf
