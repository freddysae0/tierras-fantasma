#include "common/metrics.hpp"

namespace tf {

void Metrics::increment(const std::string& name, std::uint64_t amount) {
    std::lock_guard lock(mutex_);
    counters_[name] += amount;
}

void Metrics::set(const std::string& name, std::uint64_t value) {
    std::lock_guard lock(mutex_);
    counters_[name] = value;
}

std::uint64_t Metrics::counter(const std::string& name) const {
    std::lock_guard lock(mutex_);
    const auto it = counters_.find(name);
    return it == counters_.end() ? 0 : it->second;
}

std::map<std::string, std::uint64_t> Metrics::take() {
    std::lock_guard lock(mutex_);
    auto copy = std::move(counters_);
    counters_.clear();
    return copy;
}

void Metrics::reset() {
    std::lock_guard lock(mutex_);
    counters_.clear();
}

Metrics& metrics() {
    static Metrics instance;
    return instance;
}

}  // namespace tf
