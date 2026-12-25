// System 05 · Combat (docs/sistemas/05-combate.md).
//
// install() loads combat_config.json, provides ICombat, registers the three
// client opcodes and listens to the events that take units out of the fight.
// update() runs the auto attacks and the out-of-combat timers.
#include "common/log.hpp"
#include "game/core/game_events.hpp"
#include "game/core/system.hpp"
#include "game/systems/s05_combat/combat.hpp"
#include "game/world.hpp"

#include <memory>
#include <random>

namespace tf::s05 {

namespace {

class CombatSystem final : public System {
public:
    std::string_view name() const override { return "s05_combat"; }

    bool install(World& world) override {
        auto json = world.content().load("s05_combat/combat_config.json");
        if (!json) {
            log::error("combat.config_missing", {});
            return false;
        }
        std::string error;
        auto tuning = parse_tuning(*json, error);
        if (!tuning) {
            log::error("combat.config_invalid", {{"error", error}});
            return false;
        }
        // Combat.RandomSeed fixes the dice (tests, reproducing a bug); 0 = random.
        auto seed = static_cast<std::uint64_t>(world.config().get_int("Combat.RandomSeed", 0));
        if (seed == 0) seed = (static_cast<std::uint64_t>(std::random_device{}()) << 32) | std::random_device{}();
        combat_ = std::make_shared<Combat>(world, *tuning, seed);
        world.services().provide<ICombat>(combat_);

        world.opcodes().add(Opcode::CMSG_SET_SELECTION, SessionState::in_world, [this, &world](Session& session, Packet& packet) {
            Player* player = world.player_of(session);
            const auto target = packet.payload.read_u64();
            if (player && target) combat_->handle_set_selection(*player, ObjectGuid{*target});
        });
        world.opcodes().add(Opcode::CMSG_ATTACK_START, SessionState::in_world, [this, &world](Session& session, Packet& packet) {
            Player* player = world.player_of(session);
            const auto target = packet.payload.read_u64();
            const auto ranged = packet.payload.read_u8();
            if (player && target && ranged) combat_->handle_attack_start(*player, ObjectGuid{*target}, *ranged != 0);
        });
        world.opcodes().add(Opcode::CMSG_ATTACK_STOP, SessionState::in_world, [this, &world](Session& session, Packet&) {
            if (Player* player = world.player_of(session)) combat_->stop_attack(*player);
        });

        // It may come back to a body that stayed in a fight (02, R43).
        world.events().subscribe<PlayerEnteredWorld>([this](const PlayerEnteredWorld& e) { combat_->entered_world(e.player); });
        world.events().subscribe<PlayerLeavingWorld>([this](const PlayerLeavingWorld& e) { combat_->forget(e.player); });
        world.events().subscribe<EntityDespawned>([this](const EntityDespawned& e) { combat_->forget(e.entity); });
        world.events().subscribe<PlayerDied>([this](const PlayerDied& e) { combat_->player_died(e.player); });
        return true;
    }

    void update(World&, std::chrono::milliseconds) override { combat_->update(); }

private:
    std::shared_ptr<Combat> combat_;
};

}  // namespace

}  // namespace tf::s05

namespace tf::systems {
std::unique_ptr<System> make_s05_combat() { return std::make_unique<s05::CombatSystem>(); }
}  // namespace tf::systems
