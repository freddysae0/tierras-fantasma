#include "worldserver/world.hpp"

#include "common/log.hpp"
#include "common/metrics.hpp"
#include "common/shutdown.hpp"

#include <thread>

namespace tf {

World::World(WorldSettings settings) : settings_(settings) {
    // Opcode table: grows as the systems in docs/sistemas/ are implemented.
    opcodes_.add(Opcode::CMSG_PING, SessionState::unauthenticated, handle_ping);
}

void World::update(std::chrono::milliseconds /*elapsed*/) {
    for (auto& [id, session] : sessions_) {
        session->update(opcodes_, settings_.max_packets_per_update);
    }
}

void World::run(std::optional<std::chrono::seconds> run_for) {
    using namespace std::chrono;
    const auto loop_start = SteadyClock::now();
    auto tick_start = loop_start;
    auto last_summary = loop_start;
    auto previous_tick = loop_start;

    while (!shutdown_requested()) {
        const auto now = SteadyClock::now();
        if (run_for && now - loop_start >= *run_for) break;

        update(duration_cast<milliseconds>(now - previous_tick));
        previous_tick = now;

        const auto finished = SteadyClock::now();
        const auto plan = plan_next_tick(tick_start, finished, settings_.tick);
        // Work is measured from when the loop actually woke up; how late it
        // woke up (OS timer granularity, ~15 ms on Windows) is tracked apart.
        tick_stats_.record(finished - now, plan.overrun);
        if (now - tick_start > max_wake_delay_) max_wake_delay_ = now - tick_start;
        if (plan.overrun) metrics().increment("world.tick_overruns");

        if (finished - last_summary >= settings_.summary_interval) {
            log_summary();
            last_summary = finished;
        }

        std::this_thread::sleep_until(plan.next_start);
        tick_start = plan.next_start;
    }
    log_summary();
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
               {"sessions", sessions_.size()}});
    tick_stats_.reset();
    max_wake_delay_ = {};

    for (const auto& [name, value] : metrics().take()) {
        log::info("metrics.counter", {{"name", name}, {"value", value}});
    }
}

}  // namespace tf
