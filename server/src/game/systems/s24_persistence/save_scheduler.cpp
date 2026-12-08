#include "game/systems/s24_persistence/save_scheduler.hpp"

#include <algorithm>

namespace tf::persistence {

SaveScheduler::SaveScheduler(std::uint64_t interval_ms, Random random)
    : interval_ms_(interval_ms), random_(std::move(random)) {}

std::uint64_t SaveScheduler::next_delay() {
    const double factor = 0.5 + std::clamp(random_(), 0.0, 1.0);
    return static_cast<std::uint64_t>(static_cast<double>(interval_ms_) * factor);
}

void SaveScheduler::track(ObjectGuid player, std::uint64_t now_ms) {
    if (entries_.contains(player)) return;
    entries_[player].due_ms = now_ms + next_delay();
}

void SaveScheduler::untrack(ObjectGuid player) { entries_.erase(player); }

std::vector<ObjectGuid> SaveScheduler::tracked_players() const {
    std::vector<ObjectGuid> players;
    players.reserve(entries_.size());
    for (const auto& [guid, entry] : entries_) players.push_back(guid);
    return players;
}

void SaveScheduler::request_now(ObjectGuid player, std::uint64_t now_ms) {
    auto& entry = entries_[player];
    entry.requested = true;
    // While a save is in flight, finished() honours the request.
    if (!entry.in_flight) entry.due_ms = now_ms;
}

std::vector<SaveScheduler::Due> SaveScheduler::take_due(std::uint64_t now_ms) {
    std::vector<Due> due;
    for (auto& [guid, entry] : entries_) {
        if (entry.in_flight || entry.due_ms > now_ms) continue;
        due.push_back({guid, entry.requested});
        entry.in_flight = true;
        entry.requested = false;
    }
    return due;
}

void SaveScheduler::finished(ObjectGuid player, std::uint64_t now_ms) {
    auto it = entries_.find(player);
    if (it == entries_.end()) return;  // left the world meanwhile
    auto& entry = it->second;
    entry.in_flight = false;
    entry.due_ms = entry.requested ? now_ms : now_ms + next_delay();
}

std::uint64_t SaveScheduler::due_at(ObjectGuid player) const {
    auto it = entries_.find(player);
    return it == entries_.end() ? 0 : it->second.due_ms;
}

bool SaveScheduler::in_flight(ObjectGuid player) const {
    auto it = entries_.find(player);
    return it != entries_.end() && it->second.in_flight;
}

}  // namespace tf::persistence
