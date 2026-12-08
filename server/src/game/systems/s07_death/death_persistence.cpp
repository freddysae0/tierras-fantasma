#include "game/systems/s07_death/death_persistence.hpp"

#include "common/db/database.hpp"
#include "game/world.hpp"

namespace tf::death {

namespace {

// Plain copy of one row: closures cross threads with data, never with Player&.
struct Row {
    std::int64_t guid = 0;
    int state = 0;
    std::int64_t died_at = 0;
    int killer_type = 0;
    std::uint32_t corpse_map = 0;
    double corpse_x = 0, corpse_y = 0;
    std::int64_t reclaim_delay_ms = 0;
    std::int64_t pvp_deaths = 0;
    std::int64_t pvp_window_remaining_ms = 0;
    std::int64_t weakness_remaining_ms = 0;
};

std::int64_t left(std::uint64_t until, std::uint64_t now) {
    return until > now ? static_cast<std::int64_t>(until - now) : 0;
}

}  // namespace

CharacterPart make_character_part(World& world, const DeathConfig& config) {
    CharacterPart part;
    part.name = "s07_death";

    part.load = [&world, auto_release_ms = config.auto_release_ms](db::Database& db, ObjectGuid guid) -> CharacterPart::Apply {
        auto stmt = db.prepare(
            "SELECT death_state, died_at, killer_type, corpse_map, corpse_x, corpse_y, reclaim_delay_ms,"
            " pvp_deaths_in_window, pvp_window_remaining_ms, weakness_remaining_ms"
            " FROM character_death WHERE guid = ?1");
        stmt.bind(1, static_cast<std::int64_t>(guid.counter()));
        if (!stmt.step()) return [](Player&) {};
        Row row;
        row.state = static_cast<int>(stmt.column_int(0));
        row.died_at = stmt.column_int(1);
        row.killer_type = static_cast<int>(stmt.column_int(2));
        row.corpse_map = static_cast<std::uint32_t>(stmt.column_int(3));
        row.corpse_x = stmt.column_double(4);
        row.corpse_y = stmt.column_double(5);
        row.reclaim_delay_ms = stmt.column_int(6);
        row.pvp_deaths = stmt.column_int(7);
        row.pvp_window_remaining_ms = stmt.column_int(8);
        row.weakness_remaining_ms = stmt.column_int(9);
        const std::int64_t now_unix = db::unix_now();
        return [&world, row, now_unix, auto_release_ms](Player& player) {
            auto& death = player.get_or_add<DeathComponent>();
            const auto now = world.now_ms();
            death.state = static_cast<IDeath::State>(row.state);
            death.died_at_unix = row.died_at;
            death.killer_type = static_cast<KillerType>(row.killer_type);
            death.corpse = Position{row.corpse_map, static_cast<float>(row.corpse_x), static_cast<float>(row.corpse_y),
                                    Facing::south};
            death.reclaim_not_before_ms = now + static_cast<std::uint64_t>(row.reclaim_delay_ms);
            death.pvp_deaths_in_window = static_cast<std::uint32_t>(row.pvp_deaths);
            death.pvp_window_ends_ms = now + static_cast<std::uint64_t>(row.pvp_window_remaining_ms);
            death.weakness_remaining_ms = static_cast<std::uint64_t>(row.weakness_remaining_ms);
            // R12: offline time counts for the 6-minute auto release (wall clock).
            const std::int64_t dead_ms = std::max<std::int64_t>(0, now_unix - row.died_at) * 1000;
            if (death.state == IDeath::State::corpse) {
                if (dead_ms >= auto_release_ms) {
                    death.release_on_enter = true;
                    death.auto_release_at_ms = now;
                } else {
                    death.auto_release_at_ms = now + static_cast<std::uint64_t>(auto_release_ms - dead_ms);
                }
            }
        };
    };

    part.snapshot = [&world](const Player& player) -> CharacterPart::Write {
        const auto* death = player.get<DeathComponent>();
        if (!death) return [](db::Database&) {};
        const auto now = world.now_ms();
        Row row;
        row.guid = static_cast<std::int64_t>(player.guid().counter());
        row.state = static_cast<int>(death->state);
        row.died_at = death->died_at_unix;
        row.killer_type = static_cast<int>(death->killer_type);
        row.corpse_map = death->corpse.map_id;
        row.corpse_x = death->corpse.x;
        row.corpse_y = death->corpse.y;
        row.reclaim_delay_ms = left(death->reclaim_not_before_ms, now);
        const bool window_open = death->pvp_window_ends_ms > now;
        row.pvp_deaths = window_open ? death->pvp_deaths_in_window : 0;
        row.pvp_window_remaining_ms = left(death->pvp_window_ends_ms, now);
        row.weakness_remaining_ms = static_cast<std::int64_t>(death->weakness_remaining_ms);
        return [row](db::Database& db) {
            db.prepare(
                  "INSERT OR REPLACE INTO character_death (guid, death_state, died_at, killer_type, corpse_map, corpse_x,"
                  " corpse_y, reclaim_delay_ms, pvp_deaths_in_window, pvp_window_remaining_ms, weakness_remaining_ms)"
                  " VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7, ?8, ?9, ?10, ?11)")
                .bind(1, row.guid)
                .bind(2, row.state)
                .bind(3, row.died_at)
                .bind(4, row.killer_type)
                .bind(5, row.corpse_map)
                .bind(6, row.corpse_x)
                .bind(7, row.corpse_y)
                .bind(8, row.reclaim_delay_ms)
                .bind(9, row.pvp_deaths)
                .bind(10, row.pvp_window_remaining_ms)
                .bind(11, row.weakness_remaining_ms)
                .run();
        };
    };

    part.erase = [](db::Database& db, ObjectGuid guid) {
        db.prepare("DELETE FROM character_death WHERE guid = ?1").bind(1, static_cast<std::int64_t>(guid.counter())).run();
    };
    return part;
}

}  // namespace tf::death
