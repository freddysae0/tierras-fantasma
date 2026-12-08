// Factory of system 23 · Protocolo de red (docs/sistemas/23-protocolo-de-red.md).
// The transport itself (ENet, framing, encryption) lives in common/net/; this
// system adds the per-session limits, the idle timeouts and the encryption start.
#include "common/log.hpp"
#include "game/core/game_events.hpp"
#include "game/core/system.hpp"
#include "game/systems/s23_network/network_guard.hpp"
#include "game/world.hpp"

#include <memory>
#include <vector>

namespace tf::systems {

namespace {

class NetworkSystem final : public System {
public:
    std::string_view name() const override { return "s23_network"; }

    bool install(World& world) override {
        const auto& config = world.config();
        network::NetworkSettings settings;
        settings.max_queued_packets = static_cast<std::size_t>(config.get_int("Network.MaxQueuedPackets", 2000));
        settings.max_queued_bytes = static_cast<std::size_t>(config.get_int("Network.MaxQueuedBytes", 1024 * 1024));
        settings.character_select_idle = std::chrono::seconds(config.get_int("Network.CharacterSelectIdleSeconds", 900));
        settings.in_world_idle = std::chrono::seconds(config.get_int("Network.InWorldIdleSeconds", 120));
        settings.encrypt_packets = config.get_bool("World.EncryptPackets", false);
        if (settings.max_queued_packets == 0 || settings.max_queued_bytes == 0) {
            log::error("config.invalid", {{"detail", "Network.MaxQueuedPackets and Network.MaxQueuedBytes must be positive"}});
            return false;
        }

        // Content errors are collected by the ContentStore and stop the startup.
        network::OpcodeLimits limits;
        if (auto data = world.content().load("s23_network/opcode_limits.json")) {
            std::vector<std::string> errors;
            limits = network::OpcodeLimits::parse(*data, errors);
            for (auto& error : errors) world.content().add_error(std::move(error));
        }

        guard_ = std::make_shared<network::NetworkGuard>(world, settings, std::move(limits));
        world.services().provide<INetworkGuard>(guard_);
        world.events().subscribe<SessionOpened>([this](const SessionOpened& e) { guard_->on_session_opened(e.session_id); });
        world.events().subscribe<SessionClosed>([this](const SessionClosed& e) { guard_->on_session_closed(e.session_id); });
        if (settings.encrypt_packets) {
            world.opcodes().add(Opcode::CMSG_ENCRYPTION_START, SessionState::unauthenticated,
                                [this](Session& session, Packet& packet) { guard_->handle_encryption_start(session, packet); });
        }
        log::info("network.installed", {{"encrypt_packets", settings.encrypt_packets}});
        return true;
    }

    void update(World&, std::chrono::milliseconds) override { guard_->update(); }

private:
    std::shared_ptr<network::NetworkGuard> guard_;
};

}  // namespace

std::unique_ptr<System> make_s23_network() { return std::make_unique<NetworkSystem>(); }

}  // namespace tf::systems
