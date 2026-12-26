// The world: sessions, entities, systems and the fixed-step loop.
//
// Single-threaded on purpose (docs/sistemas/24-persistencia.md and
// 21-movimiento-y-visibilidad.md): network polling, packet handlers, systems
// and DB callbacks all run on this thread, one after the other, every tick.
// Only the DB workers (and the HTTPS authserver, another process) use threads.
#pragma once

#include "common/config.hpp"
#include "common/db/db_worker.hpp"
#include "common/net/enet_transport.hpp"
#include "common/session.hpp"
#include "common/tick.hpp"
#include "game/core/character_store.hpp"
#include "game/core/content.hpp"
#include "game/core/entity.hpp"
#include "game/core/events.hpp"
#include "game/core/guid_generator.hpp"
#include "game/core/services.hpp"
#include "game/core/system.hpp"
#include "game/tick_trace.hpp"

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

namespace tf {

struct WorldSettings {
    std::chrono::milliseconds tick{50};
    std::chrono::seconds summary_interval{10};
    std::size_t max_packets_per_update = 100;
    std::uint32_t realm_id = 1;
    std::uint32_t client_version = kProtocolVersion;  // accepted client version (CMSG_AUTH_SESSION)
};

struct WorldDeps {
    const Config* config = nullptr;
    db::DbWorker* auth_db = nullptr;        // tickets, accounts (read by the core)
    db::DbWorker* characters_db = nullptr;  // characters and everything they own
    ContentStore* content = nullptr;
    net::EnetServer* network = nullptr;     // nullptr in tests that use FakeClient
};

class World {
public:
    World(WorldSettings settings, WorldDeps deps);
    ~World();

    // Creates the systems (generated list) and installs them. False = abort.
    bool install_systems(std::vector<std::unique_ptr<System>> systems);

    void run(std::optional<std::chrono::seconds> run_for);
    void update(std::chrono::milliseconds elapsed);
    void shutdown();

    // --- shared infrastructure ---
    const WorldSettings& settings() const { return settings_; }
    const Config& config() const { return *deps_.config; }
    OpcodeTable& opcodes() { return opcodes_; }
    EventBus& events() { return events_; }
    ServiceRegistry& services() { return services_; }
    CharacterStore& characters() { return character_store_; }
    ContentStore& content() { return *deps_.content; }
    db::DbWorker& auth_db() { return *deps_.auth_db; }
    db::DbWorker& characters_db() { return *deps_.characters_db; }
    // Persistent guids per type, seeded from the database (24-persistencia.md R14).
    GuidGenerator& guids() { return guids_; }

    // Milliseconds since the world started (game clock, monotonic).
    std::uint64_t now_ms() const { return now_ms_; }

    // --- sessions ---
    Session& add_session();  // tests and the network layer
    void remove_session(std::uint64_t session_id);
    Session* find_session(std::uint64_t session_id);
    std::size_t session_count() const { return sessions_.size(); }

    // --- entities ---
    std::uint64_t next_counter(GuidType type);  // runtime guids (creatures...); players use their DB guid
    Player& add_player(std::unique_ptr<Player> player);
    void remove_player(ObjectGuid guid);
    Player* find_player(ObjectGuid guid);
    Player* find_player_by_name(std::string_view name);  // case-insensitive
    Player* player_of(const Session& session);
    Creature& add_creature(std::unique_ptr<Creature> creature);
    void remove_creature(ObjectGuid guid);
    Creature* find_creature(ObjectGuid guid);
    Entity* find_entity(ObjectGuid guid);
    void for_each_player(const std::function<void(Player&)>& fn);
    void for_each_creature(const std::function<void(Creature&)>& fn);
    std::size_t player_count() const { return players_.size(); }
    std::size_t creature_count() const { return creatures_.size(); }

    // Sends to the session that controls `player` (no-op if offline).
    void send_to(const Player& player, Packet packet);

private:
    void poll_network();
    void flush_network();
    void log_summary();

    WorldSettings settings_;
    WorldDeps deps_;
    OpcodeTable opcodes_;
    EventBus events_;
    ServiceRegistry services_;
    CharacterStore character_store_;
    GuidGenerator guids_;
    std::vector<std::unique_ptr<System>> systems_;
    std::vector<std::string> system_cost_;  // name of the counter of each one: "system.<name>.update_us"

    std::unordered_map<std::uint64_t, std::unique_ptr<Session>> sessions_;
    std::unordered_map<net::ConnectionId, std::uint64_t> session_by_connection_;
    std::unordered_map<std::uint64_t, net::ConnectionId> connection_by_session_;
    std::uint64_t next_session_id_ = 1;

    std::unordered_map<ObjectGuid, std::unique_ptr<Player>, ObjectGuidHash> players_;
    std::unordered_map<ObjectGuid, std::unique_ptr<Creature>, ObjectGuidHash> creatures_;
    std::unordered_map<std::uint8_t, std::uint64_t> next_counters_;

    std::uint64_t now_ms_ = 0;
    TickStats tick_stats_;
    TickTrace tick_trace_;
    TickParts tick_parts_;  // of the last update()
    SteadyClock::duration max_wake_delay_{};
};

}  // namespace tf
