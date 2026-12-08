// Anti-flood limits per sender (docs/sistemas/14-chat.md, R24-R25).
//
// RateWindow: "N messages in W seconds" as a sliding window. The sixth say
//   in 10 s is rejected and seconds_left says when the oldest one expires.
//   (The spec calls it a token bucket; a sliding window gives exactly the
//   "N in W" of R24 and its test, without bursts after a refill.)
// DuplicateGuard: the same folded message, same chat type, within 30 s.
//   Only a hash is kept, never the text.
#pragma once

#include <cstdint>
#include <deque>
#include <optional>

namespace tf::s14 {

struct RateRule {
    std::uint32_t max_messages = 5;
    std::uint64_t window_ms = 10'000;
};

class RateWindow {
public:
    // nullopt = allowed (and counted); otherwise the seconds to wait (>= 1).
    std::optional<std::uint32_t> try_take(std::uint64_t now_ms, const RateRule& rule);

private:
    std::deque<std::uint64_t> sent_at_;
};

class DuplicateGuard {
public:
    bool is_duplicate(std::uint32_t text_hash, std::uint8_t chat_type, std::uint64_t now_ms, std::uint64_t window_ms);
    void remember(std::uint32_t text_hash, std::uint8_t chat_type, std::uint64_t now_ms);

private:
    struct Entry {
        std::uint32_t hash;
        std::uint8_t chat_type;
        std::uint64_t at_ms;
    };
    std::deque<Entry> recent_;
};

}  // namespace tf::s14
