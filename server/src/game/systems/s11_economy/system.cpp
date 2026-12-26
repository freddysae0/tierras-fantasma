// System 11 · Moneda, vendedores y comercio (docs/sistemas/11-moneda-vendedores-y-comercio.md).
//
// install() provides IMoney, ITrade and IMail, registers the CharacterPart of
// the money, loads the vendor lists (server/data/s11_economy/vendors.json)
// and the shared stock, and registers the opcodes 0x0Bxx.
#include "common/log.hpp"
#include "game/core/contracts/s11_mail.hpp"
#include "game/core/contracts/s11_money.hpp"
#include "game/core/contracts/s11_trade.hpp"
#include "game/core/game_events.hpp"
#include "game/core/system.hpp"
#include "game/systems/s11_economy/economy.hpp"
#include "game/systems/s11_economy/mail.hpp"
#include "game/systems/s11_economy/money.hpp"
#include "game/systems/s11_economy/trade.hpp"
#include "game/systems/s11_economy/vendors.hpp"
#include "game/world.hpp"

#include <memory>
#include <string>

namespace tf::s11 {

namespace {

class EconomySystem final : public System {
public:
    std::string_view name() const override { return "s11_economy"; }

    bool install(World& world) override {
        const EconomySettings settings = EconomySettings::from(world.config());

        VendorCatalog catalog;
        auto data = world.content().load_merged("s11_economy/vendors.json");
        std::string error;
        if (!data || !catalog.load(*data, error)) {
            log::error("economy.vendors_invalid", {{"error", data ? error : std::string("missing s11_economy/vendors.json")}});
            return false;
        }

        money_ = std::make_shared<MoneyService>(world);
        trade_ = std::make_shared<TradeService>(world, *money_, settings);
        mail_ = std::make_shared<MailService>(world, *money_, settings);
        vendors_ = std::make_unique<VendorService>(world, *money_, *trade_, std::move(catalog), settings);

        world.services().provide<IMoney>(money_);
        world.services().provide<ITrade>(trade_);
        world.services().provide<IMail>(mail_);
        world.characters().add_part(money_->character_part());

        vendors_->load_stock();
        trade_->load_next_id();
        vendors_->register_handlers();
        trade_->register_handlers();
        trade_->subscribe_events();
        mail_->register_handlers();
        mail_->subscribe_events();
        world.events().subscribe<PlayerEnteredWorld>([this, &world](const PlayerEnteredWorld& e) {
            if (const Player* player = world.find_player(e.player)) money_->send_money(*player, 0, MoneyReason::other);
        });
        world.events().subscribe<PlayerLeavingWorld>([this, &world](const PlayerLeavingWorld& e) {
            if (Player* player = world.find_player(e.player)) vendors_->on_player_leaving(*player);
        });
        return true;
    }

    void update(World& /*world*/, std::chrono::milliseconds elapsed) override {
        trade_->update();
        mail_->update(static_cast<std::uint64_t>(elapsed.count()));
    }

private:
    std::shared_ptr<MoneyService> money_;
    std::shared_ptr<TradeService> trade_;
    std::shared_ptr<MailService> mail_;
    std::unique_ptr<VendorService> vendors_;
};

}  // namespace

}  // namespace tf::s11

namespace tf::systems {
std::unique_ptr<System> make_s11_economy() { return std::make_unique<s11::EconomySystem>(); }
}  // namespace tf::systems
