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

}  // namespace tf::db
