// The world: owns the sessions and runs the fixed-step update loop.
#pragma once

#include "common/session.hpp"
#include "common/tick.hpp"

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <unordered_map>

namespace tf {

struct WorldSettings {
    std::chrono::milliseconds tick{50};
    std::chrono::seconds summary_interval{10};
    std::size_t max_packets_per_update = 100;
};

class World {
public:
    explicit World(WorldSettings settings);

    // Runs until shutdown is requested (Ctrl+C) or run_for has elapsed.
    void run(std::optional<std::chrono::seconds> run_for);

    // One update of the whole world (sessions now; maps, creatures, battles later).
    void update(std::chrono::milliseconds elapsed);

    std::size_t session_count() const { return sessions_.size(); }

private:
    void log_summary();

    WorldSettings settings_;
    OpcodeTable opcodes_;
    std::unordered_map<std::uint64_t, std::unique_ptr<Session>> sessions_;
    TickStats tick_stats_;
    SteadyClock::duration max_wake_delay_{};
};

}  // namespace tf
