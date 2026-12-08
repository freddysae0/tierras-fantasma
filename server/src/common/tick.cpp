#include "common/tick.hpp"

namespace tf {

TickPlan plan_next_tick(SteadyClock::time_point started, SteadyClock::time_point finished,
                        SteadyClock::duration period) {
    const auto scheduled = started + period;
    if (finished > scheduled) return TickPlan{finished, true};
    return TickPlan{scheduled, false};
}

void TickStats::record(SteadyClock::duration work, bool overrun) {
    ++ticks_;
    if (overrun) ++overruns_;
    total_ += work;
    if (work > max_) max_ = work;
}

void TickStats::reset() { *this = TickStats{}; }

SteadyClock::duration TickStats::average() const {
    if (ticks_ == 0) return SteadyClock::duration{};
    return total_ / static_cast<SteadyClock::rep>(ticks_);
}

}  // namespace tf
