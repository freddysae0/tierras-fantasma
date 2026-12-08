// The queue in front of Argon2 (docs/sistemas/01-cuentas-y-acceso.md, R9).
// Argon2 is slow on purpose, so a flood of logins could eat every core. The
// HTTPS worker threads must pass this gate before hashing: at most
// `max_concurrent` hashes at the same time and `max_waiting` requests waiting
// for a turn. When both are full the request is refused at once
// (LOGON_SERVER_BUSY) without computing anything.
#pragma once

#include <condition_variable>
#include <cstddef>
#include <mutex>
#include <optional>

namespace tf::auth {

class Argon2Gate {
public:
    Argon2Gate(std::size_t max_concurrent, std::size_t max_waiting);

    // Holding a Slot = permission to compute one hash. Released on destruction.
    class Slot {
    public:
        explicit Slot(Argon2Gate* gate) : gate_(gate) {}
        Slot(Slot&& other) noexcept : gate_(other.gate_) { other.gate_ = nullptr; }
        Slot& operator=(Slot&&) = delete;
        ~Slot();

    private:
        Argon2Gate* gate_;
    };

    // Waits for a turn if the queue has room; nullopt = queue full (busy).
    std::optional<Slot> try_enter();
    std::size_t depth() const;  // running + waiting (metric auth_argon2_queue_depth)

private:
    void release();

    std::size_t max_concurrent_;
    std::size_t max_waiting_;
    mutable std::mutex mutex_;
    std::condition_variable turn_;
    std::size_t running_ = 0;
    std::size_t inside_ = 0;  // running + waiting
};

}  // namespace tf::auth
