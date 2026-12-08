// When each player is saved (docs/sistemas/24-persistencia.md, R9-R12).
//
// Pure logic, no World: the clock (now_ms) and the random factor are passed
// in, so tests control both.
//   - Each tracked player has a due time: now + interval x (0.5 .. 1.5),
//     sorted again after every save (TrinityCore's spread of PlayerSaveInterval).
//   - request_now() makes it due at once (AzerothCore's additional saves);
//     several requests before the next take_due() give one save.
//   - A player whose save is still in flight is never returned again until
//     finished() is called (no two saves of the same player at the same time).
#pragma once

#include "game/core/entity.hpp"

#include <cstdint>
#include <functional>
#include <unordered_map>
#include <vector>

namespace tf::persistence {

class SaveScheduler {
public:
    using Random = std::function<double()>;  // uniform in [0, 1]

    SaveScheduler(std::uint64_t interval_ms, Random random);

    // Starts tracking a player (no-op if already tracked).
    void track(ObjectGuid player, std::uint64_t now_ms);
    void untrack(ObjectGuid player);
    bool tracked(ObjectGuid player) const { return entries_.contains(player); }
    std::vector<ObjectGuid> tracked_players() const;

    // Due at once (tracks the player if needed).
    void request_now(ObjectGuid player, std::uint64_t now_ms);

    struct Due {
        ObjectGuid player;
        bool requested;  // true = event save, false = periodic
    };
    // Players due at `now_ms` and not in flight; they become in flight.
    std::vector<Due> take_due(std::uint64_t now_ms);

    // The save of `player` ended (ok or not): schedules the next one.
    void finished(ObjectGuid player, std::uint64_t now_ms);

    std::uint64_t due_at(ObjectGuid player) const;
    bool in_flight(ObjectGuid player) const;

    // interval x (0.5 + random()), the staggered delay of the next save.
    std::uint64_t next_delay();

private:
    struct Entry {
        std::uint64_t due_ms = 0;
        bool requested = false;
        bool in_flight = false;
    };
    std::uint64_t interval_ms_;
    Random random_;
    std::unordered_map<ObjectGuid, Entry, ObjectGuidHash> entries_;
};

}  // namespace tf::persistence
