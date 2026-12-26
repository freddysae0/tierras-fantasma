#include "game/systems/s24_persistence/persistence.hpp"

#include "common/db/backup.hpp"
#include "common/log.hpp"
#include "common/metrics.hpp"
#include "game/core/contracts/s09_items.hpp"
#include "game/core/game_events.hpp"
#include "game/systems/s24_persistence/purge.hpp"
#include "game/world.hpp"

namespace tf::persistence {

bool read_settings(const Config& config, Settings& settings) {
    const auto save_seconds = config.get_int("Persistence.PlayerSaveIntervalSeconds", 90);
    const auto keep_days = config.get_int("CharDelete.KeepDays", 30);
    const auto purge_seconds = config.get_int("Persistence.PurgeIntervalSeconds", 86400);
    const auto backup_minutes = config.get_int("Persistence.BackupIntervalMinutes", 360);
    const auto backup_keep = config.get_int("Persistence.BackupKeep", 24);
    const auto stats_seconds = config.get_int("Persistence.StatsIntervalSeconds", 60);
    if (save_seconds <= 0 || keep_days < 0 || purge_seconds <= 0 || backup_minutes < 0 || backup_keep <= 0 ||
        stats_seconds <= 0) {
        log::error("config.invalid", {{"detail", "Persistence.* and CharDelete.KeepDays must be positive "
                                                 "(BackupIntervalMinutes and KeepDays may be 0)"}});
        return false;
    }
    settings.save_interval_ms = static_cast<std::uint64_t>(save_seconds) * 1000;
    settings.additional_saves = config.get_bool("Persistence.AdditionalSaves", true);
    settings.keep_days = keep_days;
    settings.purge_interval_ms = static_cast<std::uint64_t>(purge_seconds) * 1000;
    settings.backup_interval_ms = static_cast<std::uint64_t>(backup_minutes) * 60'000;
    settings.backup_dir = config.get_string("Persistence.BackupDir", "backups");
    settings.backup_keep = static_cast<std::size_t>(backup_keep);
    settings.stats_interval_ms = static_cast<std::uint64_t>(stats_seconds) * 1000;
    return true;
}

Persistence::Persistence(World& world, Settings settings)
    : world_(world),
      settings_(std::move(settings)),
      random_engine_(std::random_device{}()),
      scheduler_(settings_.save_interval_ms,
                 [this] { return std::uniform_real_distribution<double>(0.0, 1.0)(random_engine_); }) {}

void Persistence::install() {
    // Every save also stamps characters.last_save_at (R13). Registered last
    // (system folders install in order), so it runs after the other parts.
    world_.characters().add_part({
        "s24_persistence",
        {},
        [](const Player& player) -> CharacterPart::Write {
            const auto guid = static_cast<std::int64_t>(player.guid().counter());
            const auto now = db::unix_now();
            return [guid, now](db::Database& db) {
                db.prepare("UPDATE characters SET last_save_at = ?1 WHERE guid = ?2").bind(1, now).bind(2, guid).run();
            };
        },
        {},
    });

    auto& events = world_.events();
    events.subscribe<PlayerLeavingWorld>([this](const PlayerLeavingWorld& e) {
        if (const Player* player = world_.find_player(e.player)) save_now(*player);
        scheduler_.untrack(e.player);
    });
    if (settings_.additional_saves) {
        auto save_player = [this](ObjectGuid guid) {
            if (const Player* player = world_.find_player(guid)) request_save(*player);
        };
        events.subscribe<LevelUp>([save_player](const LevelUp& e) { save_player(e.player); });
        events.subscribe<QuestCompleted>([save_player](const QuestCompleted& e) { save_player(e.player); });
        events.subscribe<ItemLooted>([this, save_player](const ItemLooted& e) {
            // Only if we know the quality (system 09 installed).
            const auto* items = world_.services().get<IItems>();
            const ItemInfo* info = items ? items->info(e.item_id) : nullptr;
            if (info && info->quality >= ItemQuality::uncommon) save_player(e.player);
        });
        // What was spent and its cooldown: a crash cannot give them back.
        events.subscribe<ItemUsed>([save_player](const ItemUsed& e) { save_player(e.player); });
        // The event does not list the fighters: everyone online is saved (every 6 hours).
        events.subscribe<BreachBattleResolved>([this](const BreachBattleResolved&) {
            world_.for_each_player([this](Player& player) { request_save(player); });
        });
    }

    const auto now = world_.now_ms();
    next_purge_ms_ = now;  // on the first update: the purge also runs at startup
    next_backup_ms_ = settings_.backup_interval_ms ? now + settings_.backup_interval_ms : 0;
    next_stats_ms_ = now + settings_.stats_interval_ms;
}

void Persistence::update() {
    const auto now = world_.now_ms();
    track_players();
    save_due_players();
    if (now >= next_purge_ms_) {
        run_purge();
        next_purge_ms_ = now + settings_.purge_interval_ms;
    }
    if (settings_.backup_interval_ms && now >= next_backup_ms_) {
        backup_now();
        next_backup_ms_ = now + settings_.backup_interval_ms;
    }
    if (now >= next_stats_ms_) {
        log_stats();
        next_stats_ms_ = now + settings_.stats_interval_ms;
    }
}

// --------------------------------------------------------------- saves ---

void Persistence::track_players() {
    const auto now = world_.now_ms();
    world_.for_each_player([&](Player& player) { scheduler_.track(player.guid(), now); });
    for (const auto guid : scheduler_.tracked_players()) {
        if (!world_.find_player(guid)) scheduler_.untrack(guid);
    }
}

void Persistence::save_due_players() {
    for (const auto& due : scheduler_.take_due(world_.now_ms())) {
        const Player* player = world_.find_player(due.player);
        if (!player) {
            scheduler_.untrack(due.player);
            continue;
        }
        metrics().increment(due.requested ? "persistence.event_saves" : "persistence.periodic_saves");
        world_.characters().save(*player, [this, guid = due.player](bool) { scheduler_.finished(guid, world_.now_ms()); });
    }
}

void Persistence::save_now(const Player& player) { world_.characters().save(player); }

void Persistence::request_save(const Player& player) { scheduler_.request_now(player.guid(), world_.now_ms()); }

// --------------------------------------------------------------- purge ---

std::int64_t Persistence::purge_at(std::int64_t deleted_at) const {
    return deleted_at + settings_.keep_days * kSecondsPerDay;
}

void Persistence::run_purge() {
    auto result = std::make_shared<PurgeResult>();
    auto ok = std::make_shared<bool>(false);
    world_.characters_db().post(
        [parts = world_.characters().parts(), keep_days = settings_.keep_days, result, ok](db::Database& db) {
            *result = purge_deleted_characters(db, parts, db::unix_now(), keep_days);
            *ok = true;
        },
        [result, ok] {
            if (!*ok) return;  // the job threw: DbWorker logged db.job_failed
            for (const auto guid : result->purged) log::info("persistence.purged", {{"guid", guid}});
            if (!result->purged.empty()) metrics().increment("persistence.purged", result->purged.size());
            log::info("persistence.purge_done", {{"scheduled", result->scheduled},
                                                 {"restored", result->restored},
                                                 {"purged", result->purged.size()},
                                                 {"failed", result->failed}});
        });
}

// ------------------------------------------------------------- backups ---

std::filesystem::path Persistence::backup_folder(const db::Database& db) const {
    std::filesystem::path folder = settings_.backup_dir;
    if (folder.is_absolute()) return folder;
    if (db.path() == ":memory:") return std::filesystem::current_path() / folder;
    return std::filesystem::absolute(db.path()).parent_path() / folder;
}

void Persistence::backup_now() {
    backup("auth", world_.auth_db());
    backup("characters", world_.characters_db());
}

void Persistence::backup(const std::string& name, db::DbWorker& worker) {
    const auto folder = backup_folder(worker.startup_connection());  // path() is immutable: safe to read here
    auto result = std::make_shared<db::BackupResult>();
    auto removed = std::make_shared<std::size_t>(0);
    // Runs on the worker's own connection, between two jobs: never inside a save.
    worker.post(
        [name, folder, keep = settings_.backup_keep, result, removed](db::Database& db) {
            *result = db::backup_database(db, folder / db::backup_file_name(name, db::unix_now()));
            if (result->ok()) *removed = db::prune_backups(folder, name, keep);
        },
        [name, result, removed] {
            if (!result->ok()) {
                metrics().increment("persistence.backup_errors");
                log::error("persistence.backup_failed", {{"db", name}, {"error", result->error}});
                return;
            }
            metrics().increment("persistence.backups");
            log::info("persistence.backup_done", {{"db", name},
                                                  {"file", result->file.filename().string()},
                                                  {"bytes", static_cast<std::uint64_t>(result->bytes)},
                                                  {"ms", static_cast<std::int64_t>(result->took.count())},
                                                  {"pruned", *removed}});
        });
}

// --------------------------------------------------------------- stats ---

void Persistence::log_stats() {
    const std::pair<const char*, db::DbWorker*> workers[] = {{"auth", &world_.auth_db()},
                                                             {"characters", &world_.characters_db()}};
    for (const auto& [name, worker] : workers) {
        const auto stats = worker->take_stats();
        const auto average = stats.jobs ? stats.total_job_time.count() / static_cast<std::int64_t>(stats.jobs) : 0;
        log::info("db.stats", {{"db", name},
                               {"queued", stats.queued},
                               {"max_queued", stats.max_queued},
                               {"jobs", stats.jobs},
                               {"errors", stats.errors},
                               {"avg_job_us", static_cast<std::int64_t>(average)},
                               {"max_job_us", static_cast<std::int64_t>(stats.max_job_time.count())}});
    }
}

// -------------------------------------------------------------- system ---

bool PersistenceSystem::install(World& world) {
    Settings settings;
    if (!read_settings(world.config(), settings)) return false;
    persistence_ = std::make_shared<Persistence>(world, std::move(settings));
    persistence_->install();
    world.services().provide<IPersistence>(persistence_);
    return true;
}

void PersistenceSystem::update(World& /*world*/, std::chrono::milliseconds /*elapsed*/) { persistence_->update(); }

}  // namespace tf::persistence
