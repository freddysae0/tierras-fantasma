// tf_dbtool: maintenance of the SQLite databases (docs/sistemas/24-persistencia.md, R21).
//
//   tf_dbtool migrate <auth|characters> <db file>   apply the pending migrations
//   tf_dbtool status  <auth|characters> <db file>   applied, pending and changed migrations
//   tf_dbtool backup  <db file> <backup file>        hot copy (servers may be running)
//   tf_dbtool restore <backup file> <db file>        overwrite a database (servers stopped!)
//   tf_dbtool check   <db file>                      PRAGMA integrity_check
//
//   --sql-dir <folder>   migrations folder (default: server/sql of the build)
//
// Prints one JSON object per command. Exit code 0 = ok, 1 = failed, 2 = usage.
#include "common/db/backup.hpp"
#include "common/db/database.hpp"
#include "common/db/migrations.hpp"

#include <nlohmann/json.hpp>

#include <filesystem>
#include <iostream>
#include <string>
#include <vector>

namespace {

namespace fs = std::filesystem;
using nlohmann::json;

int usage() {
    std::cerr << "usage:\n"
                 "  tf_dbtool migrate <auth|characters> <db file> [--sql-dir DIR]\n"
                 "  tf_dbtool status  <auth|characters> <db file> [--sql-dir DIR]\n"
                 "  tf_dbtool backup  <db file> <backup file>\n"
                 "  tf_dbtool restore <backup file> <db file>   (with the servers stopped)\n"
                 "  tf_dbtool check   <db file>\n";
    return 2;
}

int print(const json& result) {
    std::cout << result.dump() << "\n";
    return result.value("ok", false) ? 0 : 1;
}

// Commands that read a database never create an empty one by mistake.
bool require_file(const std::string& path, json& out) {
    if (fs::is_regular_file(path)) return true;
    out = {{"ok", false}, {"error", "database not found: " + path}};
    return false;
}

json backup_json(const tf::db::BackupResult& result) {
    if (!result.ok()) return {{"ok", false}, {"error", result.error}};
    return {{"ok", true},
            {"file", result.file.string()},
            {"bytes", static_cast<std::uint64_t>(result.bytes)},
            {"ms", result.took.count()}};
}

}  // namespace

int main(int argc, char** argv) {
    std::vector<std::string> args;
    fs::path sql_dir = TF_SQL_DIR;
    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "--sql-dir" && i + 1 < argc) sql_dir = argv[++i];
        else args.push_back(arg);
    }
    if (args.size() < 2) return usage();
    const std::string& command = args[0];

    try {
        if ((command == "migrate" || command == "status") && args.size() == 3) {
            const std::string& name = args[1];
            if (name != "auth" && name != "characters") return usage();
            json out;
            if (command == "status" && !require_file(args[2], out)) return print(out);
            auto db = tf::db::Database::open(args[2]);
            if (command == "migrate") {
                const auto result = tf::db::apply_migrations(*db, sql_dir / name);
                if (!result.ok()) return print({{"ok", false}, {"error", result.error}, {"applied", result.applied}});
                return print({{"ok", true}, {"applied", result.applied}});
            }
            const auto status = tf::db::migration_status(*db, sql_dir / name);
            return print({{"ok", status.error.empty() && status.changed.empty()},
                          {"error", status.error},
                          {"applied", status.applied},
                          {"pending", status.pending},
                          {"changed", status.changed},
                          {"missing", status.missing}});
        }
        if (command == "backup" && args.size() == 3) {
            json out;
            if (!require_file(args[1], out)) return print(out);
            auto db = tf::db::Database::open(args[1]);
            return print(backup_json(tf::db::backup_database(*db, args[2])));
        }
        if (command == "restore" && args.size() == 3) {
            return print(backup_json(tf::db::restore_database(args[1], args[2])));
        }
        if (command == "check" && args.size() == 2) {
            json out;
            if (!require_file(args[1], out)) return print(out);
            auto db = tf::db::Database::open(args[1]);
            const auto lines = db->integrity_check();
            const bool ok = lines.size() == 1 && lines.front() == "ok";
            return print({{"ok", ok}, {"integrity_check", lines}});
        }
    } catch (const tf::db::DbError& e) {
        return print({{"ok", false}, {"error", e.what()}});
    }
    return usage();
}
