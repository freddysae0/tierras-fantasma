#include "auth/argon2_gate.hpp"

namespace tf::auth {

Argon2Gate::Argon2Gate(std::size_t max_concurrent, std::size_t max_waiting)
    : max_concurrent_(max_concurrent == 0 ? 1 : max_concurrent), max_waiting_(max_waiting) {}

Argon2Gate::Slot::~Slot() {
    if (gate_) gate_->release();
}

std::optional<Argon2Gate::Slot> Argon2Gate::try_enter() {
    std::unique_lock lock(mutex_);
    if (inside_ >= max_concurrent_ + max_waiting_) return std::nullopt;
    ++inside_;
    turn_.wait(lock, [this] { return running_ < max_concurrent_; });
    ++running_;
    return Slot(this);
}

std::size_t Argon2Gate::depth() const {
    std::lock_guard lock(mutex_);
    return inside_;
}

void Argon2Gate::release() {
    {
        std::lock_guard lock(mutex_);
        --running_;
        --inside_;
    }
    turn_.notify_one();
}

}  // namespace tf::auth
