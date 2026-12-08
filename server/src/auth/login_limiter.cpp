#include "auth/login_limiter.hpp"

namespace tf::auth {

// ------------------------------------------------------- SlidingWindow ---

std::size_t SlidingWindow::count(const std::string& key, std::int64_t now) {
    auto it = events_.find(key);
    if (it == events_.end()) return 0;
    auto& times = it->second;
    while (!times.empty() && times.front() <= now - window_) times.pop_front();
    if (times.empty()) {
        events_.erase(it);
        return 0;
    }
    return times.size();
}

void SlidingWindow::add(const std::string& key, std::int64_t now) { events_[key].push_back(now); }

void SlidingWindow::clear(const std::string& key) { events_.erase(key); }

void SlidingWindow::prune(std::int64_t now) {
    for (auto it = events_.begin(); it != events_.end();) {
        auto& times = it->second;
        while (!times.empty() && times.front() <= now - window_) times.pop_front();
        it = times.empty() ? events_.erase(it) : std::next(it);
    }
}

// -------------------------------------------------------- LoginLimiter ---

LoginLimiter::LoginLimiter(LoginLimits limits)
    : limits_(limits), account_failures_(limits.window_seconds), ip_failures_(limits.window_seconds) {}

std::optional<LoginLimiter::Block> LoginLimiter::blocked(const std::string& account_key, const std::string& ip_key,
                                                         std::int64_t now) {
    std::lock_guard lock(mutex_);
    auto remaining = [now](std::unordered_map<std::string, std::int64_t>& locks, const std::string& key) -> std::int64_t {
        auto it = locks.find(key);
        if (it == locks.end()) return 0;
        if (it->second <= now) {
            locks.erase(it);
            return 0;
        }
        return it->second - now;
    };
    if (const auto s = remaining(ip_locked_until_, ip_key); s > 0) return Block{"ip", s};
    if (const auto s = remaining(account_locked_until_, account_key); s > 0) return Block{"account", s};
    return std::nullopt;
}

void LoginLimiter::record_failure(const std::string& account_key, const std::string& ip_key, std::int64_t now) {
    std::lock_guard lock(mutex_);
    account_failures_.add(account_key, now);
    ip_failures_.add(ip_key, now);
    if (account_failures_.count(account_key, now) >= limits_.max_account_failures) {
        account_locked_until_[account_key] = now + limits_.lock_seconds;
        account_failures_.clear(account_key);
    }
    if (ip_failures_.count(ip_key, now) >= limits_.max_ip_failures) {
        ip_locked_until_[ip_key] = now + limits_.lock_seconds;
        ip_failures_.clear(ip_key);
    }
}

void LoginLimiter::record_success(const std::string& account_key) {
    std::lock_guard lock(mutex_);
    account_failures_.clear(account_key);
}

void LoginLimiter::prune(std::int64_t now) {
    std::lock_guard lock(mutex_);
    account_failures_.prune(now);
    ip_failures_.prune(now);
    std::erase_if(account_locked_until_, [now](const auto& entry) { return entry.second <= now; });
    std::erase_if(ip_locked_until_, [now](const auto& entry) { return entry.second <= now; });
}

// ----------------------------------------------------------- RateLimit ---

bool RateLimit::allow(const std::string& key, std::int64_t now) {
    std::lock_guard lock(mutex_);
    if (window_.count(key, now) >= max_) return false;
    window_.add(key, now);
    return true;
}

}  // namespace tf::auth
