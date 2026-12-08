// CharacterPart of system 20: achievements, criteria, titles, privacy and
// statistics in the tables of server/sql/characters/20_001_progression.sql.
//
// Saving never deletes an achievement or a title (INSERT OR IGNORE): a save
// queued before a season reward or a GM action can never undo it. Removing a
// title is an explicit DELETE (Progression::revoke_title).
#include "game/systems/s20_progression/progression.hpp"

#include <utility>

namespace tf::s20 {

namespace {

std::int64_t db_guid(ObjectGuid guid) { return static_cast<std::int64_t>(guid.counter()); }

}  // namespace

CharacterPart Progression::make_character_part() {
    CharacterPart part;
    part.name = "s20_progression";

    part.load = [](db::Database& db, ObjectGuid guid) -> CharacterPart::Apply {
        ProgressionState loaded;
        const std::int64_t id = db_guid(guid);

        auto achievements = db.prepare("SELECT achievement_id, earned_at, season_id FROM character_achievement WHERE character_guid = ?1");
        achievements.bind(1, id);
        while (achievements.step()) {
            loaded.achievements[static_cast<std::uint32_t>(achievements.column_int(0))] =
                EarnedAchievement{achievements.column_int(1), static_cast<std::uint32_t>(achievements.column_int(2))};
        }
        auto criteria = db.prepare("SELECT criteria_id, counter FROM character_achievement_progress WHERE character_guid = ?1");
        criteria.bind(1, id);
        while (criteria.step()) {
            loaded.criteria[static_cast<std::uint32_t>(criteria.column_int(0))] = static_cast<std::uint32_t>(criteria.column_int(1));
        }
        auto titles = db.prepare("SELECT title_id, earned_at, source_ref FROM character_title WHERE character_guid = ?1");
        titles.bind(1, id);
        while (titles.step()) {
            loaded.titles[static_cast<std::uint32_t>(titles.column_int(0))] = OwnedTitle{titles.column_int(1), titles.column_text(2)};
        }
        auto active = db.prepare("SELECT COALESCE(title_id, 0), show_in_chat FROM character_active_title WHERE character_guid = ?1");
        active.bind(1, id);
        if (active.step()) {
            loaded.active_title = static_cast<std::uint32_t>(active.column_int(0));
            loaded.show_in_chat = active.column_int(1) != 0;
        }
        if (loaded.active_title != 0 && !loaded.titles.contains(loaded.active_title)) loaded.active_title = 0;
        auto privacy = db.prepare(
            "SELECT hide_from_public_boards, hide_from_ingame_boards FROM character_privacy WHERE character_guid = ?1");
        privacy.bind(1, id);
        if (privacy.step()) {
            loaded.hide_public = privacy.column_int(0) != 0;
            loaded.hide_ingame = privacy.column_int(1) != 0;
        }
        auto stats = db.prepare("SELECT stat, value FROM character_stat WHERE character_guid = ?1");
        stats.bind(1, id);
        while (stats.step()) {
            const auto stat = static_cast<std::size_t>(stats.column_int(0));
            if (stat < kStatCount) loaded.stats[stat] = static_cast<std::uint32_t>(stats.column_int(1));
        }
        auto season = db.prepare("SELECT season_id, stat, value FROM character_season_stat WHERE character_guid = ?1");
        season.bind(1, id);
        while (season.step()) {
            const auto stat = static_cast<std::size_t>(season.column_int(1));
            if (stat < kStatCount) {
                loaded.season_stats[static_cast<std::uint32_t>(season.column_int(0))][stat] =
                    static_cast<std::uint32_t>(season.column_int(2));
            }
        }
        return [loaded = std::move(loaded)](Player& player) mutable {
            player.remove<ProgressionState>();
            player.add<ProgressionState>(std::move(loaded));
        };
    };

    part.snapshot = [](const Player& player) -> CharacterPart::Write {
        const auto* st = player.get<ProgressionState>();
        if (!st) return {};
        struct Copy {
            std::map<std::uint32_t, EarnedAchievement> achievements;
            std::map<std::uint32_t, std::uint32_t> criteria;
            std::map<std::uint32_t, OwnedTitle> titles;
            std::uint32_t active_title;
            bool show_in_chat, hide_public, hide_ingame;
            std::uint8_t faction;
            StatArray stats;
            std::map<std::uint32_t, StatArray> season_stats;
        };
        Copy copy{st->achievements, st->criteria,  st->titles,   st->active_title,
                  st->show_in_chat, st->hide_public, st->hide_ingame, static_cast<std::uint8_t>(player.faction),
                  st->stats,        st->season_stats};
        const std::int64_t id = db_guid(player.guid());
        const std::int64_t now = db::unix_now();
        return [copy = std::move(copy), id, now](db::Database& db) {
            auto achievement = db.prepare(
                "INSERT OR IGNORE INTO character_achievement (character_guid, achievement_id, earned_at, season_id) VALUES (?1, ?2, ?3, ?4)");
            for (const auto& [aid, earned] : copy.achievements) {
                achievement.reset();
                achievement.bind(1, id).bind(2, aid).bind(3, earned.earned_at).bind(4, earned.season_id).run();
            }
            auto progress = db.prepare(
                "INSERT INTO character_achievement_progress (character_guid, criteria_id, counter, updated_at) VALUES (?1, ?2, ?3, ?4)"
                " ON CONFLICT(character_guid, criteria_id) DO UPDATE SET counter = excluded.counter, updated_at = excluded.updated_at"
                " WHERE counter <> excluded.counter");
            for (const auto& [cid, counter] : copy.criteria) {
                progress.reset();
                progress.bind(1, id).bind(2, cid).bind(3, counter).bind(4, now).run();
            }
            auto title = db.prepare(
                "INSERT OR IGNORE INTO character_title (character_guid, title_id, earned_at, source_ref) VALUES (?1, ?2, ?3, ?4)");
            for (const auto& [tid, owned] : copy.titles) {
                title.reset();
                title.bind(1, id).bind(2, tid).bind(3, owned.earned_at).bind(4, owned.source_ref).run();
            }
            auto active = db.prepare(
                "INSERT OR REPLACE INTO character_active_title (character_guid, title_id, show_in_chat) VALUES (?1, ?2, ?3)");
            active.bind(1, id);
            if (copy.active_title != 0) active.bind(2, copy.active_title);
            else active.bind_null(2);
            active.bind(3, copy.show_in_chat ? 1 : 0).run();
            db.prepare(
                  "INSERT OR REPLACE INTO character_privacy (character_guid, hide_from_public_boards, hide_from_ingame_boards, faction_side)"
                  " VALUES (?1, ?2, ?3, ?4)")
                .bind(1, id)
                .bind(2, copy.hide_public ? 1 : 0)
                .bind(3, copy.hide_ingame ? 1 : 0)
                .bind(4, static_cast<int>(copy.faction))
                .run();
            auto stat = db.prepare("INSERT OR REPLACE INTO character_stat (character_guid, stat, value) VALUES (?1, ?2, ?3)");
            for (std::size_t i = 0; i < kStatCount; ++i) {
                if (copy.stats[i] == 0) continue;
                stat.reset();
                stat.bind(1, id).bind(2, static_cast<int>(i)).bind(3, copy.stats[i]).run();
            }
            auto season = db.prepare(
                "INSERT OR REPLACE INTO character_season_stat (season_id, character_guid, stat, value) VALUES (?1, ?2, ?3, ?4)");
            for (const auto& [season_id, values] : copy.season_stats) {
                for (std::size_t i = 0; i < kStatCount; ++i) {
                    if (values[i] == 0) continue;
                    season.reset();
                    season.bind(1, season_id).bind(2, id).bind(3, static_cast<int>(i)).bind(4, values[i]).run();
                }
            }
        };
    };

    part.erase = [](db::Database& db, ObjectGuid guid) {
        const std::int64_t id = db_guid(guid);
        for (const char* sql : {
                 "DELETE FROM character_achievement WHERE character_guid = ?1",
                 "DELETE FROM character_achievement_progress WHERE character_guid = ?1",
                 "DELETE FROM character_title WHERE character_guid = ?1",
                 "DELETE FROM character_active_title WHERE character_guid = ?1",
                 "DELETE FROM character_privacy WHERE character_guid = ?1",
                 "DELETE FROM character_stat WHERE character_guid = ?1",
                 "DELETE FROM character_season_stat WHERE character_guid = ?1",
                 "DELETE FROM leaderboard_snapshot WHERE character_guid = ?1",
             }) {
            db.prepare(sql).bind(1, id).run();
        }
    };
    return part;
}

}  // namespace tf::s20
