#include "game/systems/s02_characters/character_part.hpp"

#include "game/core/contracts/s02_characters.hpp"
#include "game/world.hpp"

#include <stdexcept>

namespace tf::characters {

namespace {

// Plain copy of the row: crosses from the DB thread to the world thread.
struct BaseRow {
    std::uint32_t account_id = 0;
    std::string name;
    std::uint8_t race_id = 0, class_id = 0, gender = 0, level = 1;
    Position position;
    Faction faction = Faction::none;
    Appearance appearance;
    std::uint32_t zone_id = 0, at_login = 0, played_total_s = 0;
    std::int64_t save_revision = 0;
};

std::uint8_t u8(const db::Statement& s, int column) { return static_cast<std::uint8_t>(s.column_int(column)); }

}  // namespace

CharacterPart make_base_part(World& world) {
    CharacterPart part;
    part.name = "s02_characters";

    part.load = [](db::Database& db, ObjectGuid guid) -> CharacterPart::Apply {
        auto s = db.prepare(
            "SELECT account_id, name, race_id, class_id, gender, level, map_id, position_x, position_y, facing,"
            " faction, zone_id, body_type, skin_tone, head, hair_style, hair_color, beard, at_login,"
            " played_total_s, save_revision FROM characters WHERE guid = ?1");
        s.bind(1, static_cast<std::int64_t>(guid.counter()));
        if (!s.step()) throw std::runtime_error("character row not found");
        BaseRow row;
        row.account_id = static_cast<std::uint32_t>(s.column_int(0));
        row.name = s.column_text(1);
        row.race_id = u8(s, 2);
        row.class_id = u8(s, 3);
        row.gender = u8(s, 4);
        row.level = u8(s, 5);
        row.position.map_id = static_cast<std::uint32_t>(s.column_int(6));
        row.position.x = static_cast<float>(s.column_double(7));
        row.position.y = static_cast<float>(s.column_double(8));
        row.position.facing = static_cast<Facing>(s.column_int(9) & 3);
        row.faction = static_cast<Faction>(s.column_int(10));
        row.zone_id = static_cast<std::uint32_t>(s.column_int(11));
        row.appearance.body_type = u8(s, 12);
        row.appearance.skin_tone = u8(s, 13);
        row.appearance.head = u8(s, 14);
        row.appearance.hair_style = u8(s, 15);
        row.appearance.hair_color = u8(s, 16);
        row.appearance.beard = u8(s, 17);
        row.at_login = static_cast<std::uint32_t>(s.column_int(18));
        row.played_total_s = static_cast<std::uint32_t>(s.column_int(19));
        row.save_revision = s.column_int(20);

        return [row](Player& player) {
            player.account_id = row.account_id;
            player.name = row.name;
            player.race_id = row.race_id;
            player.class_id = row.class_id;
            player.gender = row.gender;
            player.level = row.level;
            player.faction = row.faction;
            player.position = row.position;
            player.get_or_add<Appearance>() = row.appearance;
            auto& info = player.get_or_add<CharacterInfo>();
            info.zone_id = row.zone_id;
            info.at_login = row.at_login;
            info.played_total_s = row.played_total_s;
            info.save_revision = row.save_revision;
        };
    };

    part.snapshot = [&world](const Player& player) -> CharacterPart::Write {
        const auto counter = static_cast<std::int64_t>(player.guid().counter());
        const auto level = static_cast<int>(player.level);
        const auto position = player.position;
        const auto* info = player.get<CharacterInfo>();
        if (!info) {
            // A Player that 02 did not load (test harness): position and level only.
            return [=](db::Database& db) {
                db.prepare("UPDATE characters SET level = ?1, map_id = ?2, position_x = ?3, position_y = ?4,"
                           " facing = ?5, last_save_at = ?6 WHERE guid = ?7")
                    .bind(1, level)
                    .bind(2, position.map_id)
                    .bind(3, static_cast<double>(position.x))
                    .bind(4, static_cast<double>(position.y))
                    .bind(5, static_cast<int>(position.facing))
                    .bind(6, db::unix_now())
                    .bind(7, counter)
                    .run();
            };
        }
        const auto revision = ++info->save_revision;
        const auto played = info->played_total_s + static_cast<std::uint32_t>((world.now_ms() - info->entered_ms) / 1000);
        const auto zone = info->zone_id;
        const auto at_login = info->at_login;
        const int online = info->online ? 1 : 0;
        const int resting = info->logout_resting ? 1 : 0;
        return [=](db::Database& db) {
            // The revision guard drops a save older than the one stored (R51).
            db.prepare("UPDATE characters SET level = ?1, map_id = ?2, position_x = ?3, position_y = ?4, facing = ?5,"
                       " zone_id = ?6, at_login = ?7, online = ?8, is_logout_resting = ?9, played_total_s = ?10,"
                       " save_revision = ?11, last_save_at = ?12,"
                       " logout_at = CASE WHEN ?8 = 0 THEN ?12 ELSE logout_at END"
                       " WHERE guid = ?13 AND save_revision < ?11")
                .bind(1, level)
                .bind(2, position.map_id)
                .bind(3, static_cast<double>(position.x))
                .bind(4, static_cast<double>(position.y))
                .bind(5, static_cast<int>(position.facing))
                .bind(6, zone)
                .bind(7, at_login)
                .bind(8, online)
                .bind(9, resting)
                .bind(10, played)
                .bind(11, revision)
                .bind(12, db::unix_now())
                .bind(13, counter)
                .run();
        };
    };

    part.erase = [](db::Database& db, ObjectGuid guid) {
        db.prepare("DELETE FROM characters WHERE guid = ?1").bind(1, static_cast<std::int64_t>(guid.counter())).run();
    };
    return part;
}

}  // namespace tf::characters
