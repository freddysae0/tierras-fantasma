// System 24 · Persistencia (docs/sistemas/24-persistencia.md).
//
// The database layer itself (Database, DbWorker, migrations, backups) lives in
// common/db/ and the CharacterStore in game/core/. This system adds what runs
// while the world is up:
//   - staggered periodic saves, saves after important events and on leaving;
//   - the daily purge of deleted characters;
//   - periodic hot backups with retention;
//   - the db.stats log line with the health of each DB worker.
#pragma once

#include "common/config.hpp"
#include "common/db/db_worker.hpp"
#include "game/core/contracts/s24_persistence.hpp"
#include "game/core/system.hpp"
#include "game/systems/s24_persistence/save_scheduler.hpp"

#include <chrono>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <random>
#include <string>

namespace tf::persistence {

struct Settings {
    std::uint64_t save_interval_ms = 90'000;
    bool additional_saves = true;
    std::int64_t keep_days = 30;
    std::uint64_t purge_interval_ms = 86'400'000;
    std::uint64_t backup_interval_ms = 360ull * 60'000;  // 0 = off
    std::string backup_dir = "backups";
    std::size_t backup_keep = 24;
    std::uint64_t stats_interval_ms = 60'000;
};

// Reads Persistence.* and CharDelete.KeepDays. False (logged) if invalid.
bool read_settings(const Config& config, Settings& settings);

class Persistence : public IPersistence {
public:
    Persistence(World& world, Settings settings);

    void install();
    void update();

    // IPersistence
    void request_save(const Player& player) override;
    std::int64_t purge_at(std::int64_t deleted_at) const override;
    void backup_now() override;

    void run_purge();
    SaveScheduler& scheduler() { return scheduler_; }

private:
    void track_players();
    void save_due_players();
    void save_now(const Player& player);
    void backup(const std::string& name, db::DbWorker& worker);
    void log_stats();
    std::filesystem::path backup_folder(const db::Database& db) const;

    World& world_;
    Settings settings_;
    std::mt19937 random_engine_;
    SaveScheduler scheduler_;
    std::uint64_t next_purge_ms_ = 0;  // 0 = on the first update
    std::uint64_t next_backup_ms_ = 0;
    std::uint64_t next_stats_ms_ = 0;
};

class PersistenceSystem : public System {
public:
    std::string_view name() const override { return "s24_persistence"; }
    bool install(World& world) override;
    void update(World& world, std::chrono::milliseconds elapsed) override;

private:
    std::shared_ptr<Persistence> persistence_;
};

}  // namespace tf::persistence
