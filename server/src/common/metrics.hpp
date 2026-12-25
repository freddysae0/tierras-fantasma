// In-memory counters, summarised periodically in the logs (event "metrics.summary").
// Later they will also be exported in Prometheus format.
#pragma once

#include <cstdint>
#include <map>
#include <mutex>
#include <string>

namespace tf {

class Metrics {
public:
    void increment(const std::string& name, std::uint64_t amount = 1);
    // A value and not a count (copies open now): the last one set is the one that shows.
    void set(const std::string& name, std::uint64_t value);
    std::uint64_t counter(const std::string& name) const;

    // Copies the counters and clears them (used for periodic summaries).
    std::map<std::string, std::uint64_t> take();
    void reset();

private:
    mutable std::mutex mutex_;
    std::map<std::string, std::uint64_t> counters_;
};

Metrics& metrics();

}  // namespace tf
