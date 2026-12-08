#include "game/systems/s24_persistence/purge.hpp"

#include "common/log.hpp"

namespace tf::persistence {

PurgeResult purge_deleted_characters(db::Database& db, const std::vector<CharacterPart>& parts, std::int64_t now,
                                     std::int64_t keep_days) {
    PurgeResult result;
    {
        db::Transaction tx(db);
        db.prepare(
              "INSERT INTO character_purge (guid, deleted_at, purge_at)"
              " SELECT guid, deleted_at, deleted_at + ?1 FROM characters WHERE deleted_at IS NOT NULL"
              " ON CONFLICT (guid) DO NOTHING")
            .bind(1, keep_days * kSecondsPerDay)
            .run();
        result.scheduled = db.changes();
        db.exec(
            "DELETE FROM character_purge WHERE guid NOT IN"
            " (SELECT guid FROM characters WHERE deleted_at IS NOT NULL)");
        result.restored = db.changes();
        tx.commit();
    }

    std::vector<std::uint64_t> due;
    {
        auto select = db.prepare("SELECT guid FROM character_purge WHERE purge_at <= ?1 ORDER BY guid");
        select.bind(1, now);
        while (select.step()) due.push_back(static_cast<std::uint64_t>(select.column_int(0)));
    }

    for (const auto counter : due) {
        const auto guid = ObjectGuid::make(GuidType::player, counter);
        try {
            db::Transaction tx(db);
            for (const auto& part : parts) {
                if (part.erase) part.erase(db, guid);
            }
            db.prepare("DELETE FROM characters WHERE guid = ?1 AND deleted_at IS NOT NULL")
                .bind(1, static_cast<std::int64_t>(counter))
                .run();
            db.prepare("DELETE FROM character_purge WHERE guid = ?1").bind(1, static_cast<std::int64_t>(counter)).run();
            tx.commit();
            result.purged.push_back(counter);
        } catch (const std::exception& e) {
            ++result.failed;
            log::error("persistence.purge_failed", {{"guid", counter}, {"error", e.what()}});
        }
    }
    return result;
}

}  // namespace tf::persistence
