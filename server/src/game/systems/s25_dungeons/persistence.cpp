// What is saved of a character (server/sql/characters/25_001_dungeons.sql).
// It goes in the same transaction as its position (24): both always agree.
#include "common/db/database.hpp"
#include "game/systems/s25_dungeons/dungeons.hpp"

namespace tf::s25 {

CharacterPart make_character_part() {
    CharacterPart part;
    part.name = "s25_dungeons";

    part.load = [](db::Database& db, ObjectGuid guid) -> CharacterPart::Apply {
        const auto id = static_cast<std::int64_t>(guid.counter());
        DungeonPresence saved;
        auto row = db.prepare("SELECT copy_id, dungeon_id, exit_map, exit_x, exit_y FROM character_dungeon WHERE guid = ?1");
        row.bind(1, id);
        if (row.step()) {
            saved.copy_id = static_cast<std::uint64_t>(row.column_int(0));
            saved.dungeon_id = static_cast<std::uint32_t>(row.column_int(1));
            saved.exit = Position{static_cast<std::uint32_t>(row.column_int(2)), static_cast<float>(row.column_double(3)),
                                  static_cast<float>(row.column_double(4)), Facing::south};
        }
        auto entries = db.prepare("SELECT copy_id, entered_at FROM character_dungeon_entry WHERE guid = ?1");
        entries.bind(1, id);
        while (entries.step()) saved.entered[static_cast<std::uint64_t>(entries.column_int(0))] = entries.column_int(1);
        return [saved](Player& player) { player.add<DungeonPresence>(saved); };
    };

    part.snapshot = [](const Player& player) -> CharacterPart::Write {
        const auto* found = player.get<DungeonPresence>();
        if (!found) return [](db::Database&) {};
        const auto id = static_cast<std::int64_t>(player.guid().counter());
        return [presence = *found, id](db::Database& db) {
            db.prepare("DELETE FROM character_dungeon WHERE guid = ?1").bind(1, id).run();
            if (presence.copy_id != 0) {
                db.prepare("INSERT INTO character_dungeon (guid, copy_id, dungeon_id, exit_map, exit_x, exit_y)"
                           " VALUES (?1, ?2, ?3, ?4, ?5, ?6)")
                    .bind(1, id)
                    .bind(2, static_cast<std::int64_t>(presence.copy_id))
                    .bind(3, presence.dungeon_id)
                    .bind(4, presence.exit.map_id)
                    .bind(5, static_cast<double>(presence.exit.x))
                    .bind(6, static_cast<double>(presence.exit.y))
                    .run();
            }
            db.prepare("DELETE FROM character_dungeon_entry WHERE guid = ?1").bind(1, id).run();
            for (const auto& [copy, when] : presence.entered) {
                db.prepare("INSERT INTO character_dungeon_entry (guid, copy_id, entered_at) VALUES (?1, ?2, ?3)")
                    .bind(1, id)
                    .bind(2, static_cast<std::int64_t>(copy))
                    .bind(3, when)
                    .run();
            }
        };
    };

    part.erase = [](db::Database& db, ObjectGuid guid) {
        const auto id = static_cast<std::int64_t>(guid.counter());
        db.prepare("DELETE FROM character_dungeon WHERE guid = ?1").bind(1, id).run();
        db.prepare("DELETE FROM character_dungeon_entry WHERE guid = ?1").bind(1, id).run();
    };
    return part;
}

}  // namespace tf::s25
