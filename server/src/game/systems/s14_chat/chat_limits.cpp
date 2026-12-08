#include "game/systems/s14_chat/chat_limits.hpp"

#include <algorithm>

namespace tf::s14 {

std::optional<std::uint32_t> RateWindow::try_take(std::uint64_t now_ms, const RateRule& rule) {
    while (!sent_at_.empty() && now_ms >= sent_at_.front() + rule.window_ms) sent_at_.pop_front();
    if (rule.max_messages == 0) return static_cast<std::uint32_t>((rule.window_ms + 999) / 1000);
    if (sent_at_.size() >= rule.max_messages) {
        const std::uint64_t wait_ms = sent_at_.front() + rule.window_ms - now_ms;
        return static_cast<std::uint32_t>(std::max<std::uint64_t>(1, (wait_ms + 999) / 1000));
    }
    sent_at_.push_back(now_ms);
    return std::nullopt;
}

bool DuplicateGuard::is_duplicate(std::uint32_t text_hash, std::uint8_t chat_type, std::uint64_t now_ms,
                                  std::uint64_t window_ms) {
    while (!recent_.empty() && now_ms >= recent_.front().at_ms + window_ms) recent_.pop_front();
    return std::any_of(recent_.begin(), recent_.end(),
                       [&](const Entry& e) { return e.hash == text_hash && e.chat_type == chat_type; });
}

void DuplicateGuard::remember(std::uint32_t text_hash, std::uint8_t chat_type, std::uint64_t now_ms) {
    recent_.push_back({text_hash, chat_type, now_ms});
    if (recent_.size() > 64) recent_.pop_front();  // bounded memory per player
}

}  // namespace tf::s14
