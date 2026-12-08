// Opening a database at startup: path from config, migrations applied.
#pragma once

#include "common/config.hpp"
#include "common/db/database.hpp"

#include <filesystem>
#include <memory>
#include <string>

namespace tf::db {

// Folder with server/sql/ (compile-time default, Database.SqlDir overrides).
std::filesystem::path sql_dir(const Config& config);

// Opens `path` (relative paths are relative to base_dir), applies the
// migrations of sql_dir/<name>/ and returns it. nullptr (logged) on failure.
std::unique_ptr<Database> open_and_migrate(const std::string& name, const std::string& path,
                                           const std::filesystem::path& base_dir, const Config& config);

}  // namespace tf::db
