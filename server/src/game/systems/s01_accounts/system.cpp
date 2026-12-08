// Factory of system 01 · Cuentas y acceso (worldserver side). The authserver
// part lives in server/src/auth/.
#include "game/core/game_events.hpp"
#include "game/core/system.hpp"
#include "game/systems/s01_accounts/accounts.hpp"
#include "game/world.hpp"

#include <memory>

namespace tf::systems {

namespace {

class AccountsSystem final : public System {
public:
    std::string_view name() const override { return "s01_accounts"; }

    bool install(World& world) override {
        accounts::AccountsSettings settings;
        settings.auth_timeout = std::chrono::seconds(world.config().get_int("Accounts.AuthTimeoutSeconds", 10));
        settings.sanction_check = std::chrono::seconds(world.config().get_int("Accounts.SanctionCheckSeconds", 60));
        service_ = std::make_shared<accounts::AccountService>(world, settings);
        world.services().provide<IAuthGate>(service_);
        world.services().provide<IAccounts>(service_);
        world.events().subscribe<SessionOpened>([this](const SessionOpened& e) { service_->on_session_opened(e.session_id); });
        world.events().subscribe<SessionClosed>([this](const SessionClosed& e) { service_->on_session_closed(e.session_id); });
        return true;
    }

    void update(World&, std::chrono::milliseconds elapsed) override { service_->update(elapsed); }

private:
    std::shared_ptr<accounts::AccountService> service_;
};

}  // namespace

std::unique_ptr<System> make_s01_accounts() { return std::make_unique<AccountsSystem>(); }

}  // namespace tf::systems
