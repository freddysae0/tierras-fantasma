// CharacterPart of system 13: professions, recipes and Vigor
// (tables in server/sql/characters/13_001_professions.sql).
#include "common/db/database.hpp"
#include "game/systems/s13_professions/professions.hpp"

#include <algorithm>

namespace tf::s13 {

CharacterPart Professions::make_character_part() {
    CharacterPart part;
    part.name = "s13_professions";
    const Settings settings = settings_;

    part.load = [settings](db::Database& db, ObjectGuid guid) -> CharacterPart::Apply {
        const auto id = static_cast<std::int64_t>(guid.counter());
        ProfessionState loaded;
        loaded.initialized = true;
        loaded.vigor = settings.max_vigor;

        auto professions = db.prepare(
            "SELECT profession_id, skill, max_skill, rank, learned_at FROM character_profession WHERE guid = ?1");
        professions.bind(1, id);
        while (professions.step()) {
            loaded.professions[static_cast<std::uint32_t>(professions.column_int(0))] = LearnedProfession{
                static_cast<std::uint16_t>(professions.column_int(1)), static_cast<std::uint16_t>(professions.column_int(2)),
                static_cast<std::uint8_t>(professions.column_int(3)), professions.column_int(4)};
        }
        auto recipes = db.prepare("SELECT recipe_id, learned_at FROM character_recipe WHERE guid = ?1");
        recipes.bind(1, id);
        while (recipes.step()) loaded.recipes[static_cast<std::uint32_t>(recipes.column_int(0))] = recipes.column_int(1);

        auto vigor = db.prepare("SELECT vigor, regen_ms, updated_at FROM character_vigor WHERE guid = ?1");
        vigor.bind(1, id);
        if (vigor.step()) {
            // Offline regeneration: points earned since the last save (decision C1).
            const std::int64_t offline_ms = std::max<std::int64_t>(0, db::unix_now() - vigor.column_int(2)) * 1000;
            const std::int64_t progress = vigor.column_int(1) + offline_ms;
            const std::int64_t points = vigor.column_int(0) + progress / std::max<std::uint32_t>(1, settings.vigor_regen_ms);
            loaded.vigor = static_cast<std::uint16_t>(std::min<std::int64_t>(points, settings.max_vigor));
            loaded.vigor_regen_ms = loaded.vigor >= settings.max_vigor
                                        ? 0
                                        : static_cast<std::uint32_t>(progress % std::max<std::uint32_t>(1, settings.vigor_regen_ms));
        }
        return [loaded](Player& player) { player.get_or_add<ProfessionState>() = loaded; };
    };

    part.snapshot = [settings](const Player& player) -> CharacterPart::Write {
        ProfessionState copy;
        if (const auto* s = player.get<ProfessionState>()) {
            copy.professions = s->professions;
            copy.recipes = s->recipes;
            copy.vigor = s->initialized ? s->vigor : settings.max_vigor;
            copy.vigor_regen_ms = s->vigor_regen_ms;
        } else {
            copy.vigor = settings.max_vigor;
        }
        const auto id = static_cast<std::int64_t>(player.guid().counter());
        return [copy, id](db::Database& db) {
            db.prepare("DELETE FROM character_profession WHERE guid = ?1").bind(1, id).run();
            db.prepare("DELETE FROM character_recipe WHERE guid = ?1").bind(1, id).run();
            for (const auto& [profession_id, learned] : copy.professions) {
                db.prepare(
                      "INSERT INTO character_profession (guid, profession_id, skill, max_skill, rank, learned_at)"
                      " VALUES (?1, ?2, ?3, ?4, ?5, ?6)")
                    .bind(1, id)
                    .bind(2, profession_id)
                    .bind(3, static_cast<int>(learned.skill))
                    .bind(4, static_cast<int>(learned.max_skill))
                    .bind(5, static_cast<int>(learned.rank))
                    .bind(6, learned.learned_at)
                    .run();
            }
            for (const auto& [recipe_id, learned_at] : copy.recipes) {
                db.prepare("INSERT INTO character_recipe (guid, recipe_id, learned_at) VALUES (?1, ?2, ?3)")
                    .bind(1, id)
                    .bind(2, recipe_id)
                    .bind(3, learned_at)
                    .run();
            }
            db.prepare(
                  "INSERT INTO character_vigor (guid, vigor, regen_ms, updated_at) VALUES (?1, ?2, ?3, ?4)"
                  " ON CONFLICT(guid) DO UPDATE SET vigor = excluded.vigor, regen_ms = excluded.regen_ms,"
                  " updated_at = excluded.updated_at")
                .bind(1, id)
                .bind(2, static_cast<int>(copy.vigor))
                .bind(3, copy.vigor_regen_ms)
                .bind(4, db::unix_now())
                .run();
        };
    };

    part.erase = [](db::Database& db, ObjectGuid guid) {
        const auto id = static_cast<std::int64_t>(guid.counter());
        for (const char* sql : {"DELETE FROM character_profession WHERE guid = ?1", "DELETE FROM character_recipe WHERE guid = ?1",
                                "DELETE FROM character_vigor WHERE guid = ?1"}) {
            db.prepare(sql).bind(1, id).run();
        }
    };
    return part;
}

}  // namespace tf::s13
