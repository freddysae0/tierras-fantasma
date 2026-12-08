// Purge of deleted characters (docs/sistemas/24-persistencia.md, R16-R18),
// like CharDelete.KeepDays in the WoW emulators.
//
// Runs on the characters DB worker:
//   1. characters with deleted_at enter character_purge with
//      purge_at = deleted_at + keep_days (once: later changes do not move it);
//   2. restored characters (deleted_at back to NULL) leave character_purge;
//   3. every character whose purge_at has passed is erased for good: the
//      erase of each CharacterPart, its characters row and its
//      character_purge row, in one transaction per character.
#pragma once

#include "common/db/database.hpp"
#include "game/core/character_store.hpp"

#include <cstdint>
#include <vector>

namespace tf::persistence {

constexpr std::int64_t kSecondsPerDay = 86400;

struct PurgeResult {
    std::int64_t scheduled = 0;  // newly added to character_purge
    std::int64_t restored = 0;   // removed from character_purge (no longer deleted)
    std::vector<std::uint64_t> purged;  // characters.guid erased for good
    std::int64_t failed = 0;     // characters whose purge threw (retried next run)
};

PurgeResult purge_deleted_characters(db::Database& db, const std::vector<CharacterPart>& parts, std::int64_t now,
                                     std::int64_t keep_days);

}  // namespace tf::persistence
