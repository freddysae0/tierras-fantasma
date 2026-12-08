#include "common/db/migrations.hpp"

#include "common/crypto.hpp"
#include "common/log.hpp"

#include <algorithm>
#include <fstream>
#include <sstream>

namespace tf::db {

MigrationResult apply_migrations(Database& db, const std::filesystem::path& folder) {
    MigrationResult result;
    db.exec(
        "CREATE TABLE IF NOT EXISTS schema_migrations ("
        " name TEXT PRIMARY KEY, sha256 TEXT NOT NULL, applied_at INTEGER NOT NULL)");

    std::error_code ec;
    if (!std::filesystem::is_directory(folder, ec)) {
        result.error = "migrations folder not found: " + folder.string();
        return result;
    }
    std::vector<std::filesystem::path> files;
    for (const auto& entry : std::filesystem::directory_iterator(folder)) {
        if (entry.is_regular_file() && entry.path().extension() == ".sql") files.push_back(entry.path());
    }
    std::sort(files.begin(), files.end());

    for (const auto& file : files) {
        std::ifstream in(file, std::ios::binary);
        std::stringstream buffer;
        buffer << in.rdbuf();
        const std::string sql = buffer.str();
        const std::string name = file.filename().string();
        const std::string hash = crypto::to_hex(crypto::sha256(sql));

        // The "already applied?" check runs inside the transaction (BEGIN
        // IMMEDIATE takes the write lock): the authserver and the worldserver
        // may start at the same time and must not apply a file twice.
        try {
            Transaction tx(db);
            auto existing = db.prepare("SELECT sha256 FROM schema_migrations WHERE name = ?1");
            existing.bind(1, name);
            if (existing.step()) {
                if (existing.column_text(0) != hash) {
                    result.error = "migration " + name + " changed after being applied; add a new file instead";
                    return result;
                }
                continue;  // the transaction rolls back: nothing was written
            }
            db.exec(sql);
            db.prepare("INSERT INTO schema_migrations (name, sha256, applied_at) VALUES (?1, ?2, ?3)")
                .bind(1, name)
                .bind(2, hash)
                .bind(3, unix_now())
                .run();
            tx.commit();
        } catch (const DbError& e) {
            result.error = "migration " + name + " failed: " + e.what();
            return result;
        }
        result.applied.push_back(name);
        log::info("db.migration_applied", {{"db", db.path()}, {"file", name}});
    }
    return result;
}

}  // namespace tf::db
