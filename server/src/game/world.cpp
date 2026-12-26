#include "game/world.hpp"

#include "common/log.hpp"
#include "common/metrics.hpp"
#include "common/shutdown.hpp"
#include "game/core/contracts/s23_network.hpp"
#include "game/core/core_handlers.hpp"
#include "game/core/game_events.hpp"

#include <algorithm>
#include <cctype>
#include <thread>

namespace tf {

namespace {

// Microseconds since the last call.
class Lap {
public:
    std::int64_t take() {
        const auto now = SteadyClock::now();
        const auto took = std::chrono::duration_cast<std::chrono::microseconds>(now - last_).count();
        last_ = now;
        return took;
    }

private:
    SteadyClock::time_point last_ = SteadyClock::now();
};

}  // namespace

World::World(WorldSettings settings, WorldDeps deps)
    : settings_(settings),
      deps_(deps),
      character_store_(deps.characters_db),
      guids_(deps.characters_db ? &deps.characters_db->startup_connection() : nullptr) {
    install_core(*this);
}

World::~World() = default;

bool World::install_systems(std::vector<std::unique_ptr<System>> systems) {
    systems_ = std::move(systems);
    for (auto& system : systems_) {
        if (!system->install(*this)) {
            log::error("world.system_install_failed", {{"system", std::string(system->name())}});
            return false;
        }
        system_cost_.push_back("system." + std::string(system->name()) + ".update_us");
        log::debug("world.system_installed", {{"system", std::string(system->name())}});
    }
    if (deps_.content && !deps_.content->errors().empty()) {
        for (const auto& error : deps_.content->errors()) log::error("content.error", {{"error", error}});
        return false;
    }
    log::info("world.systems_installed", {{"count", systems_.size()}});
    return true;
}

// --------------------------------------------------------------- loop ---

void World::update(std::chrono::milliseconds elapsed) {
    now_ms_ += static_cast<std::uint64_t>(elapsed.count());
    Lap lap;
    poll_network();
    tick_parts_.poll = lap.take();

    // System 23 (if installed) sees every packet first: limits and encryption.
    INetworkGuard* guard = services_.get<INetworkGuard>();
    for (auto& [id, session] : sessions_) {
        session->update(opcodes_, settings_.max_packets_per_update, guard);
    }
    tick_parts_.sessions = lap.take();
    for (std::size_t i = 0; i < systems_.size(); ++i) {
        const auto started = SteadyClock::now();
        systems_[i]->update(*this, elapsed);
        const auto took = std::chrono::duration_cast<std::chrono::microseconds>(SteadyClock::now() - started).count();
        if (took > 0) metrics().increment(system_cost_[i], static_cast<std::uint64_t>(took));
    }

    tick_parts_.systems = lap.take();
    if (deps_.auth_db) deps_.auth_db->process_callbacks();
    if (deps_.characters_db) deps_.characters_db->process_callbacks();
    tick_parts_.db = lap.take();
    flush_network();
    tick_parts_.flush = lap.take();
}

void World::run(std::optional<std::chrono::seconds> run_for) {
    using namespace std::chrono;
    const auto loop_start = SteadyClock::now();
    auto tick_start = loop_start;
    auto last_summary = loop_start;
    auto previous_tick = loop_start;
    const auto trace_file = deps_.config ? deps_.config->get_string("World.TickTraceFile", "") : std::string{};
    if (!trace_file.empty() && !tick_trace_.open(trace_file)) log::warn("world.tick_trace_failed", {{"path", trace_file}});

    while (!shutdown_requested()) {
        const auto now = SteadyClock::now();
        const auto now_unix = system_clock::now().time_since_epoch();
        if (run_for && now - loop_start >= *run_for) break;

        update(duration_cast<milliseconds>(now - previous_tick));
        previous_tick = now;

        const auto finished = SteadyClock::now();
        const auto plan = plan_next_tick(tick_start, finished, settings_.tick);
        // Work is measured from when the loop actually woke up; how late it
        // woke up (OS timer granularity, ~15 ms on Windows) is tracked apart.
        tick_stats_.record(finished - now, plan.overrun);
        tick_trace_.write(duration_cast<microseconds>(now_unix).count(), duration_cast<microseconds>(finished - now).count(),
                          tick_parts_, players_.size());
        if (now - tick_start > max_wake_delay_) max_wake_delay_ = now - tick_start;
        if (plan.overrun) metrics().increment("world.tick_overruns");

        if (finished - last_summary >= settings_.summary_interval) {
            log_summary();
            last_summary = finished;
        }

        std::this_thread::sleep_until(plan.next_start);
        tick_start = plan.next_start;
    }
    shutdown();
    log_summary();
}

void World::shutdown() {
    for (auto& system : systems_) system->shutdown(*this);
    // Every player still online is saved (and the queue drained) before exit.
    for (auto& [guid, player] : players_) character_store_.save(*player);
    if (deps_.characters_db) {
        deps_.characters_db->drain();
        deps_.characters_db->process_callbacks();
    }
}

void World::log_summary() {
    using namespace std::chrono;
    log::info("world.tick_summary",
              {{"ticks", tick_stats_.ticks()},
               {"tick_ms", static_cast<std::int64_t>(settings_.tick.count())},
               {"avg_us", static_cast<std::int64_t>(duration_cast<microseconds>(tick_stats_.average()).count())},
               {"max_us", static_cast<std::int64_t>(duration_cast<microseconds>(tick_stats_.max()).count())},
               {"overruns", tick_stats_.overruns()},
               {"max_wake_delay_us", static_cast<std::int64_t>(duration_cast<microseconds>(max_wake_delay_).count())},
               {"sessions", sessions_.size()},
               {"players", players_.size()}});
    tick_stats_.reset();
    max_wake_delay_ = {};

    for (const auto& [name, value] : metrics().take()) {
        log::info("metrics.counter", {{"name", name}, {"value", value}});
    }
}

// ------------------------------------------------------------ network ---

void World::poll_network() {
    if (!deps_.network) return;
    net::ServerEvents events;
    events.on_connect = [this](net::ConnectionId connection, const std::string&) {
        Session& session = add_session();
        session_by_connection_[connection] = session.id();
        connection_by_session_[session.id()] = connection;
    };
    events.on_packet = [this](net::ConnectionId connection, Packet packet) {
        auto it = session_by_connection_.find(connection);
        if (it == session_by_connection_.end()) return;
        if (Session* session = find_session(it->second)) session->queue(std::move(packet));
    };
    events.on_disconnect = [this](net::ConnectionId connection) {
        auto it = session_by_connection_.find(connection);
        if (it == session_by_connection_.end()) return;
        const auto session_id = it->second;
        session_by_connection_.erase(it);
        connection_by_session_.erase(session_id);
        remove_session(session_id);
    };
    // A frame that does not parse or decrypt: tell the client why, then close (spec 23 R23).
    events.on_malformed = [this](net::ConnectionId connection) {
        auto it = session_by_connection_.find(connection);
        Session* session = it == session_by_connection_.end() ? nullptr : find_session(it->second);
        if (session) {
            session->close(SessionCloseReason::PROTOCOL_ERROR);
        } else {
            deps_.network->disconnect(connection);
        }
    };
    events.cipher_for = [this](net::ConnectionId connection) -> net::PacketCipher* {
        auto it = session_by_connection_.find(connection);
        Session* session = it == session_by_connection_.end() ? nullptr : find_session(it->second);
        return session ? session->cipher().get() : nullptr;
    };
    deps_.network->poll(events);
}

void World::flush_network() {
    // Without network (tests with FakeClient) the packets stay in each
    // session's outbox, where the test reads them.
    if (!deps_.network) return;
    for (auto& [id, session] : sessions_) {
        auto it = connection_by_session_.find(id);
        if (it == connection_by_session_.end()) continue;
        for (const auto& packet : session->take_outbox()) {
            deps_.network->send(it->second, packet, static_cast<net::Channel>(packet.channel), session->cipher().get());
        }
        if (session->close_requested()) deps_.network->disconnect(it->second);
    }
    deps_.network->flush();
}

// ----------------------------------------------------------- sessions ---

Session& World::add_session() {
    const auto id = next_session_id_++;
    auto& slot = sessions_[id];
    slot = std::make_unique<Session>(id);
    events_.publish(SessionOpened{id});
    return *slot;
}

void World::remove_session(std::uint64_t session_id) {
    auto it = sessions_.find(session_id);
    if (it == sessions_.end()) return;
    events_.publish(SessionClosed{session_id, ObjectGuid{it->second->player_guid()}});
    sessions_.erase(it);
}

Session* World::find_session(std::uint64_t session_id) {
    auto it = sessions_.find(session_id);
    return it == sessions_.end() ? nullptr : it->second.get();
}

// ----------------------------------------------------------- entities ---

std::uint64_t World::next_counter(GuidType type) { return ++next_counters_[static_cast<std::uint8_t>(type)]; }

Player& World::add_player(std::unique_ptr<Player> player) {
    auto& slot = players_[player->guid()];
    slot = std::move(player);
    return *slot;
}

void World::remove_player(ObjectGuid guid) { players_.erase(guid); }

Player* World::find_player(ObjectGuid guid) {
    auto it = players_.find(guid);
    return it == players_.end() ? nullptr : it->second.get();
}

Player* World::find_player_by_name(std::string_view name) {
    auto lower = [](std::string_view s) {
        std::string out(s);
        std::transform(out.begin(), out.end(), out.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        return out;
    };
    const auto wanted = lower(name);
    for (auto& [guid, player] : players_) {
        if (lower(player->name) == wanted) return player.get();
    }
    return nullptr;
}

Player* World::player_of(const Session& session) {
    return session.player_guid() ? find_player(ObjectGuid{session.player_guid()}) : nullptr;
}

Creature& World::add_creature(std::unique_ptr<Creature> creature) {
    auto& slot = creatures_[creature->guid()];
    slot = std::move(creature);
    return *slot;
}

void World::remove_creature(ObjectGuid guid) { creatures_.erase(guid); }

Creature* World::find_creature(ObjectGuid guid) {
    auto it = creatures_.find(guid);
    return it == creatures_.end() ? nullptr : it->second.get();
}

Entity* World::find_entity(ObjectGuid guid) {
    switch (guid.type()) {
        case GuidType::player: return find_player(guid);
        case GuidType::creature: return find_creature(guid);
        default: return nullptr;
    }
}

void World::for_each_player(const std::function<void(Player&)>& fn) {
    for (auto& [guid, player] : players_) fn(*player);
}

void World::for_each_creature(const std::function<void(Creature&)>& fn) {
    for (auto& [guid, creature] : creatures_) fn(*creature);
}

void World::send_to(const Player& player, Packet packet) {
    if (Session* session = find_session(player.session_id)) session->send(std::move(packet));
}

}  // namespace tf
