// In-memory limits of the authserver (docs/sistemas/01-cuentas-y-acceso.md,
// R17-R19). If the server restarts the counters are lost, and nothing serious
// happens. A block is always temporary: it never turns into a ban, so nobody
// can lock someone else out for good by failing their password on purpose.
#pragma once

#include <cstddef>
#include <cstdint>
#include <deque>
#include <mutex>
#include <optional>
#include <string>
#include <unordered_map>

namespace tf::auth {

// Timestamps of events per key inside a sliding window.
class SlidingWindow {
public:
    explicit SlidingWindow(std::int64_t window_seconds) : window_(window_seconds) {}
    std::size_t count(const std::string& key, std::int64_t now);
    void add(const std::string& key, std::int64_t now);
    void clear(const std::string& key);
    void prune(std::int64_t now);  // drops empty keys (periodic maintenance)

private:
    std::int64_t window_;
    std::unordered_map<std::string, std::deque<std::int64_t>> events_;
};

struct LoginLimits {
    std::int64_t window_seconds = 15 * 60;
    std::size_t max_account_failures = 5;
    std::size_t max_ip_failures = 20;
    std::int64_t lock_seconds = 15 * 60;
};

class LoginLimiter {
public:
    explicit LoginLimiter(LoginLimits limits = {});

    struct Block {
        const char* scope;  // "account" or "ip"
        std::int64_t remaining_seconds;
    };
    // Keys are already digests (the username lowered, the keyed IP digest).
    std::optional<Block> blocked(const std::string& account_key, const std::string& ip_key, std::int64_t now);
    void record_failure(const std::string& account_key, const std::string& ip_key, std::int64_t now);
    // R19: a correct login resets the account counter, not the IP one.
    void record_success(const std::string& account_key);
    void prune(std::int64_t now);

private:
    LoginLimits limits_;
    std::mutex mutex_;
    SlidingWindow account_failures_;
    SlidingWindow ip_failures_;
    std::unordered_map<std::string, std::int64_t> account_locked_until_;
    std::unordered_map<std::string, std::int64_t> ip_locked_until_;
};

// "At most N per window" (realm tickets per account, R21 table).
class RateLimit {
public:
    RateLimit(std::size_t max_events, std::int64_t window_seconds) : max_(max_events), window_(window_seconds) {}
    // Records the event and returns true if it is within the limit.
    bool allow(const std::string& key, std::int64_t now);

private:
    std::size_t max_;
    std::mutex mutex_;
    SlidingWindow window_;
};

}  // namespace tf::auth
