// Schema migrations, like the DB updater of TrinityCore/AzerothCore but simpler:
// every *.sql file of a folder is applied once, in file-name order, inside a
// transaction, and recorded in schema_migrations with its SHA-256.
//
// File names: NN_MMM_description.sql, where NN is the system number of
// docs/sistemas/ (00 = core) and MMM a counter inside that system. Sorting by
// name applies the core first and each system's files in order, and two
// systems never write the same file.
//
// An applied file must never change: if its hash differs, startup fails.
// To change a table, add a new migration.
#pragma once

#include "common/db/database.hpp"

#include <filesystem>
#include <string>
#include <vector>

namespace tf::db {

struct MigrationResult {
    std::vector<std::string> applied;  // files applied in this run
    std::string error;                 // empty on success
    bool ok() const { return error.empty(); }
};

MigrationResult apply_migrations(Database& db, const std::filesystem::path& folder);

// What apply_migrations would do, without changing anything (tf_dbtool status).
struct MigrationStatus {
    std::vector<std::string> applied;  // in the folder and applied with the same hash
    std::vector<std::string> pending;  // in the folder, not applied yet
    std::vector<std::string> changed;  // applied, but the file has changed since (startup would fail)
    std::vector<std::string> missing;  // applied, but the file is no longer in the folder
    std::string error;
};

MigrationStatus migration_status(Database& db, const std::filesystem::path& folder);

}  // namespace tf::db
