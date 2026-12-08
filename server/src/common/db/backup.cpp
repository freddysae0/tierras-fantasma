#include "common/db/backup.hpp"

#include <algorithm>
#include <cstdio>
#include <ctime>
#include <vector>

namespace tf::db {

namespace {

// Copies with the online backup API into "<dest>.tmp", then renames.
BackupResult copy_into(Database& source, const std::filesystem::path& dest) {
    BackupResult result;
    result.file = dest;
    const auto start = std::chrono::steady_clock::now();
    auto temporary = dest;
    temporary += ".tmp";
    std::error_code ec;
    if (dest.has_parent_path()) std::filesystem::create_directories(dest.parent_path(), ec);
    std::filesystem::remove(temporary, ec);
    try {
        source.backup_to(temporary.string());
    } catch (const DbError& e) {
        std::filesystem::remove(temporary, ec);
        result.error = e.what();
        return result;
    }
    std::filesystem::rename(temporary, dest, ec);
    if (ec) {
        std::filesystem::remove(temporary, ec);
        result.error = "rename to " + dest.string() + " failed";
        return result;
    }
    result.bytes = std::filesystem::file_size(dest, ec);
    result.took = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - start);
    return result;
}

}  // namespace

BackupResult backup_database(Database& db, const std::filesystem::path& dest) { return copy_into(db, dest); }

BackupResult restore_database(const std::filesystem::path& backup, const std::filesystem::path& target) {
    std::error_code ec;
    if (!std::filesystem::is_regular_file(backup, ec)) {
        BackupResult result;
        result.error = "backup not found: " + backup.string();
        return result;
    }
    try {
        auto source = Database::open(backup.string());
        // The old WAL and shared-memory files belong to the replaced database.
        for (const char* suffix : {"-wal", "-shm"}) {
            auto side = target;
            side += suffix;
            std::filesystem::remove(side, ec);
        }
        return copy_into(*source, target);
    } catch (const DbError& e) {
        BackupResult result;
        result.error = e.what();
        return result;
    }
}

std::string backup_file_name(const std::string& database, std::int64_t unix_seconds) {
    const std::time_t time = static_cast<std::time_t>(unix_seconds);
    std::tm utc{};
#ifdef _WIN32
    gmtime_s(&utc, &time);
#else
    gmtime_r(&time, &utc);
#endif
    char stamp[32];
    std::strftime(stamp, sizeof(stamp), "%Y%m%d-%H%M%S", &utc);
    return database + "-" + stamp + ".db";
}

std::size_t prune_backups(const std::filesystem::path& folder, const std::string& database, std::size_t keep) {
    std::vector<std::filesystem::path> backups;
    std::error_code ec;
    const std::string prefix = database + "-";
    for (const auto& entry : std::filesystem::directory_iterator(folder, ec)) {
        const auto name = entry.path().filename().string();
        if (entry.is_regular_file() && name.starts_with(prefix) && name.ends_with(".db")) {
            backups.push_back(entry.path());
        }
    }
    if (backups.size() <= keep) return 0;
    std::sort(backups.begin(), backups.end());  // names sort by time: oldest first
    const std::size_t extra = backups.size() - keep;
    std::size_t removed = 0;
    for (std::size_t i = 0; i < extra; ++i) {
        if (std::filesystem::remove(backups[i], ec)) ++removed;
    }
    return removed;
}

}  // namespace tf::db
