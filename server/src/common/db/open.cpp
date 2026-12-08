#include "common/db/open.hpp"

#include "common/db/migrations.hpp"
#include "common/log.hpp"

namespace tf::db {

std::filesystem::path sql_dir(const Config& config) { return config.get_string("Database.SqlDir", TF_SQL_DIR); }

std::unique_ptr<Database> open_and_migrate(const std::string& name, const std::string& path,
                                           const std::filesystem::path& base_dir, const Config& config) {
    std::filesystem::path full = path;
    if (path != ":memory:" && full.is_relative()) full = base_dir / full;
    try {
        auto db = Database::open(path == ":memory:" ? path : full.string());
        const auto result = apply_migrations(*db, sql_dir(config) / name);
        if (!result.ok()) {
            log::error("db.migrations_failed", {{"db", name}, {"error", result.error}});
            return nullptr;
        }
        log::info("db.ready", {{"db", name}, {"path", db->path()}, {"applied", result.applied.size()}});
        return db;
    } catch (const DbError& e) {
        log::error("db.open_failed", {{"db", name}, {"error", e.what()}});
        return nullptr;
    }
}

}  // namespace tf::db
