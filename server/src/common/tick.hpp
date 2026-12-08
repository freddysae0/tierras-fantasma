// Fixed-step tick scheduling for the world loop.
// If a tick takes longer than its budget, the next one starts immediately and
// the loop does NOT try to "catch up" with a burst of ticks (that would make
// an overloaded server even slower).
#pragma once

#include <chrono>
#include <cstdint>

namespace tf {

using SteadyClock = std::chrono::steady_clock;

struct TickPlan {
    SteadyClock::time_point next_start;
    bool overrun;
};

// started: when the tick began; finished: when its work ended.
TickPlan plan_next_tick(SteadyClock::time_point started, SteadyClock::time_point finished,
                        SteadyClock::duration period);

class TickStats {
public:
    void record(SteadyClock::duration work, bool overrun);
    void reset();

    std::uint64_t ticks() const { return ticks_; }
    std::uint64_t overruns() const { return overruns_; }
    SteadyClock::duration max() const { return max_; }
    SteadyClock::duration average() const;

private:
    std::uint64_t ticks_ = 0;
    std::uint64_t overruns_ = 0;
    SteadyClock::duration total_{};
    SteadyClock::duration max_{};
};

}  // namespace tf
