// Wall clock of system 18 (UTC Unix seconds). The bells follow real time, not
// the world's monotonic game clock. Tests provide a fake through the service
// registry, so they can jump to any date (summer-time change days included):
//
//     auto clock = std::make_shared<tf::breaches::FixedClock>(utc_seconds);
//     tw.world().services().provide<tf::breaches::IBreachClock>(clock);
//     clock->now = ...;   // move time
#pragma once

#include <cstdint>

namespace tf::breaches {

class IBreachClock {
public:
    virtual ~IBreachClock() = default;
    virtual std::int64_t utc_now() const = 0;
};

class FixedClock final : public IBreachClock {
public:
    explicit FixedClock(std::int64_t start) : now(start) {}
    std::int64_t utc_now() const override { return now; }
    std::int64_t now;
};

}  // namespace tf::breaches
