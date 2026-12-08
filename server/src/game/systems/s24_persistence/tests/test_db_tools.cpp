// Database tooling of docs/sistemas/24-persistencia.md: DbWorker metrics (R5),
// hot backups and restore (R19-R20), integrity check and migration status (R21).
#include "common/db/backup.hpp"
#include "common/db/database.hpp"
#include "common/db/db_worker.hpp"
#include "common/db/migrations.hpp"
#include "s24_temp.hpp"
#include "tests/tf_test.hpp"

#include <filesystem>
#include <fstream>
#include <mutex>
#include <stdexcept>

using namespace tf;

namespace {

using tf::test::s24::fresh_folder;

std::int64_t count_rows(db::Database& db, const char* table) {
    auto s = db.prepare(std::string("SELECT COUNT(*) FROM ") + table);
    s.step();
    return s.column_int(0);
}

}  // namespace

TF_TEST(db_worker_stats_count_jobs_errors_and_queue) {
    auto db = db::Database::open(":memory:");
    db::DbWorker worker(std::move(db), db::DbWorker::Mode::synchronous);
    worker.post([](db::Database& d) { d.exec("CREATE TABLE t (v INTEGER)"); });
    worker.post([](db::Database&) { throw std::runtime_error("boom"); });
    worker.post([](db::Database& d) { d.exec("INSERT INTO t VALUES (1)"); });

    const auto stats = worker.take_stats();
    TF_CHECK_EQ(stats.jobs, 3u);
    TF_CHECK_EQ(stats.errors, 1u);
    TF_CHECK(stats.max_job_time >= std::chrono::microseconds(0));
    TF_CHECK(stats.total_job_time >= stats.max_job_time);
    // take_stats() starts a new window.
    TF_CHECK_EQ(worker.stats().jobs, 0u);
}

TF_TEST(db_worker_stats_track_max_queue_depth_when_threaded) {
    const auto dir = fresh_folder("queue");
    auto db = db::Database::open((dir / "q.db").string());
    db::DbWorker worker(std::move(db), db::DbWorker::Mode::threaded);
    std::mutex gate;
    gate.lock();  // the first job blocks the worker until we have queued more
    worker.post([&gate](db::Database&) { std::lock_guard hold(gate); });
    for (int i = 0; i < 5; ++i) worker.post([](db::Database&) {});
    gate.unlock();
    worker.drain();
    const auto stats = worker.stats();
    TF_CHECK_EQ(stats.jobs, 6u);
    TF_CHECK(stats.max_queued >= 5u);
    TF_CHECK_EQ(stats.queued, 0u);
}

TF_TEST(db_backup_copies_a_live_database_and_restore_brings_it_back) {
    const auto dir = fresh_folder("backup");
    const auto live_path = (dir / "characters.db").string();
    auto live = db::Database::open(live_path);
    live->exec("CREATE TABLE t (v INTEGER); INSERT INTO t VALUES (1), (2), (3);");

    const auto backup_path = dir / "copy.db";
    const auto result = db::backup_database(*live, backup_path);
    TF_CHECK(result.ok());
    TF_CHECK(result.bytes > 0);
    TF_CHECK(std::filesystem::exists(backup_path));
    TF_CHECK(!std::filesystem::exists(backup_path.string() + ".tmp"));

    // The live database moves on (a bad change), then we restore the copy.
    live->exec("DELETE FROM t");
    live.reset();
    const auto restored = db::restore_database(backup_path, live_path);
    TF_CHECK(restored.ok());
    auto again = db::Database::open(live_path);
    TF_CHECK_EQ(count_rows(*again, "t"), 3);
}

TF_TEST(db_backup_of_an_in_memory_database_works) {
    const auto dir = fresh_folder("backup_memory");
    auto db = db::Database::open(":memory:");
    db->exec("CREATE TABLE t (v INTEGER); INSERT INTO t VALUES (7);");
    TF_CHECK(db::backup_database(*db, dir / "m.db").ok());
    auto copy = db::Database::open((dir / "m.db").string());
    TF_CHECK_EQ(count_rows(*copy, "t"), 1);
}

TF_TEST(db_backup_retention_keeps_only_the_newest) {
    const auto dir = fresh_folder("retention");
    for (const char* name : {"characters-20261201-000000.db", "characters-20261202-000000.db",
                             "characters-20261203-000000.db", "characters-20261204-000000.db",
                             "auth-20261201-000000.db", "notes.txt"}) {
        std::ofstream(dir / name) << "x";
    }
    const auto removed = db::prune_backups(dir, "characters", 2);
    TF_CHECK_EQ(removed, 2u);
    TF_CHECK(!std::filesystem::exists(dir / "characters-20261201-000000.db"));
    TF_CHECK(!std::filesystem::exists(dir / "characters-20261202-000000.db"));
    TF_CHECK(std::filesystem::exists(dir / "characters-20261203-000000.db"));
    TF_CHECK(std::filesystem::exists(dir / "characters-20261204-000000.db"));
    TF_CHECK(std::filesystem::exists(dir / "auth-20261201-000000.db"));  // other database
    TF_CHECK(std::filesystem::exists(dir / "notes.txt"));
}

TF_TEST(db_backup_file_name_has_database_and_utc_time) {
    // 2026-12-08 15:30:05 UTC
    TF_CHECK_EQ(db::backup_file_name("characters", 1796743805), std::string("characters-20261208-153005.db"));
}

TF_TEST(db_integrity_check_of_a_healthy_database_is_ok) {
    auto db = db::Database::open(":memory:");
    db->exec("CREATE TABLE t (v INTEGER PRIMARY KEY); INSERT INTO t VALUES (1);");
    const auto problems = db->integrity_check();
    TF_CHECK_EQ(problems.size(), 1u);
    TF_CHECK_EQ(problems.front(), std::string("ok"));
}

TF_TEST(db_migration_status_lists_applied_pending_and_changed) {
    const auto dir = fresh_folder("status");
    std::ofstream(dir / "00_001_core.sql") << "CREATE TABLE a (id INTEGER);";
    auto db = db::Database::open(":memory:");
    TF_CHECK(db::apply_migrations(*db, dir).ok());
    std::ofstream(dir / "05_001_combat.sql") << "CREATE TABLE b (id INTEGER);";

    auto status = db::migration_status(*db, dir);
    TF_CHECK(status.error.empty());
    TF_CHECK_EQ(status.applied.size(), 1u);
    TF_CHECK_EQ(status.pending.size(), 1u);
    TF_CHECK_EQ(status.pending.front(), std::string("05_001_combat.sql"));
    TF_CHECK(status.changed.empty());

    std::ofstream(dir / "00_001_core.sql") << "CREATE TABLE a (id INTEGER, x TEXT);";
    status = db::migration_status(*db, dir);
    TF_CHECK_EQ(status.changed.size(), 1u);
}
