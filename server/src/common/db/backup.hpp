// Hot backups of the SQLite databases (docs/sistemas/24-persistencia.md, R19-R20).
//
// backup_database() copies a live database with SQLite's online backup API
// into "<dest>.tmp" and renames it when it is complete, so a half-written
// copy never looks like a good one. Backups are named
// <database>-YYYYMMDD-HHMMSS.db (UTC), which sorts by time, and
// prune_backups() keeps only the newest N of each database.
#pragma once

#include "common/db/database.hpp"

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string>

namespace tf::db {

struct BackupResult {
    std::filesystem::path file;
    std::uintmax_t bytes = 0;
    std::chrono::milliseconds took{0};
    std::string error;  // empty on success
    bool ok() const { return error.empty(); }
};

// Copies `db` (may be in use by other connections) into `dest`.
BackupResult backup_database(Database& db, const std::filesystem::path& dest);

// Overwrites the database file `target` with the backup `backup`.
// Only with the servers stopped (tf_dbtool restore).
BackupResult restore_database(const std::filesystem::path& backup, const std::filesystem::path& target);

// "<database>-YYYYMMDD-HHMMSS.db" for the UTC time `unix_seconds`.
std::string backup_file_name(const std::string& database, std::int64_t unix_seconds);

// Deletes the oldest "<database>-*.db" files in `folder` beyond `keep`.
// Returns how many were deleted.
std::size_t prune_backups(const std::filesystem::path& folder, const std::string& database, std::size_t keep);

}  // namespace tf::db
