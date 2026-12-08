// System 07 · Muerte y resurrección (docs/sistemas/07-muerte-y-resurreccion.md).
//
// install(): loads death_config.json and graveyards.json from
// server/data/s07_death/, provides IDeath, registers the opcodes of
// shared/protocol/opcodes/07-death.json and the CharacterPart that saves the
// death state (table character_death).
#include "common/log.hpp"
#include "common/metrics.hpp"
#include "game/core/game_events.hpp"
#include "game/core/system.hpp"
#include "game/systems/s07_death/death_persistence.hpp"
#include "game/systems/s07_death/death_service.hpp"
#include "game/world.hpp"

#include <memory>

namespace tf::systems {

namespace {

using death::DeathService;

class DeathSystem final : public System {
public:
    std::string_view name() const override { return "s07_death"; }

    bool install(World& world) override {
        auto& content = world.content();
        const auto config_json = content.load("s07_death/death_config.json");
        const auto graveyards_json = content.load("s07_death/graveyards.json");
        if (!config_json || !graveyards_json) return fail("content");
        std::string error;
        auto config = death::parse_config(*config_json, error);
        if (!config) {
            content.add_error("s07_death/death_config.json: " + error);
            return fail("death_config");
        }
        auto graveyards = death::parse_graveyards(*graveyards_json, error);
        if (!graveyards) {
            content.add_error("s07_death/graveyards.json: " + error);
            return fail("graveyards");
        }

        service_ = std::make_shared<DeathService>(world, *config, std::move(*graveyards));
        world.services().provide<IDeath>(service_);
        world.characters().add_part(death::make_character_part(world, *config));
        auto svc = service_;
        world.events().subscribe<PlayerEnteredWorld>([&world, svc](const PlayerEnteredWorld& e) {
            if (Player* player = world.find_player(e.player)) svc->on_entered_world(*player);
        });
        register_opcodes(world);
        return true;
    }

    void update(World& /*world*/, std::chrono::milliseconds elapsed) override {
        service_->update(static_cast<std::uint64_t>(elapsed.count()));
    }

private:
    static bool fail(const char* reason) {
        log::error("system.install_failed", {{"system", "s07_death"}, {"reason", reason}});
        return false;
    }

    void register_opcodes(World& world) {
        auto svc = service_;
        auto& opcodes = world.opcodes();
        opcodes.add(Opcode::CMSG_REPOP_REQUEST, SessionState::in_world, [&world, svc](Session& session, Packet&) {
            if (Player* player = world.player_of(session)) svc->handle_repop(*player);
        });
        opcodes.add(Opcode::CMSG_RECLAIM_CORPSE, SessionState::in_world, [&world, svc](Session& session, Packet&) {
            if (Player* player = world.player_of(session)) svc->handle_reclaim_corpse(*player);
        });
        opcodes.add(Opcode::CMSG_SPIRIT_HEALER_ACTIVATE, SessionState::in_world, [&world, svc](Session& session, Packet& packet) {
            Player* player = world.player_of(session);
            const auto npc = packet.payload.read_u64();
            if (!player || !npc) {
                metrics().increment("death.malformed");
                return;
            }
            svc->handle_spirit_healer(*player, ObjectGuid{*npc});
        });
        opcodes.add(Opcode::CMSG_RESURRECT_RESPONSE, SessionState::in_world, [&world, svc](Session& session, Packet& packet) {
            Player* player = world.player_of(session);
            const auto caster = packet.payload.read_u64();
            const auto accept = packet.payload.read_u8();
            if (!player || !caster || !accept || *accept > 1) {
                metrics().increment("death.malformed");
                return;
            }
            svc->handle_resurrect_response(*player, ObjectGuid{*caster}, *accept == 1);
        });
    }

    std::shared_ptr<DeathService> service_;
};

}  // namespace

std::unique_ptr<System> make_s07_death() { return std::make_unique<DeathSystem>(); }

}  // namespace tf::systems
