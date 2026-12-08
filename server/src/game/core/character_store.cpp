#include "game/core/character_store.hpp"

#include "common/log.hpp"
#include "common/metrics.hpp"

namespace tf {

void CharacterStore::load(ObjectGuid guid, std::function<void(bool, std::vector<CharacterPart::Apply>)> done) {
    struct Result {
        bool ok = true;
        std::vector<CharacterPart::Apply> applies;
    };
    auto result = std::make_shared<Result>();
    db_->post(
        [parts = parts_, guid, result](db::Database& db) {
            try {
                for (const auto& part : parts) {
                    if (part.load) result->applies.push_back(part.load(db, guid));
                }
            } catch (const std::exception& e) {
                result->ok = false;
                log::error("character.load_failed", {{"guid", guid.raw}, {"error", e.what()}});
            }
        },
        [result, done = std::move(done)] { done(result->ok, std::move(result->applies)); });
}

void CharacterStore::save(const Player& player, std::function<void(bool)> done) {
    std::vector<CharacterPart::Write> writes;
    for (const auto& part : parts_) {
        if (part.snapshot) writes.push_back(part.snapshot(player));
    }
    auto ok = std::make_shared<bool>(true);
    const auto guid = player.guid();
    db_->post(
        [writes = std::move(writes), ok, guid](db::Database& db) {
            try {
                db::Transaction tx(db);
                for (const auto& write : writes) {
                    if (write) write(db);
                }
                tx.commit();
                metrics().increment("character.saves");
            } catch (const std::exception& e) {
                *ok = false;
                metrics().increment("character.save_errors");
                log::error("character.save_failed", {{"guid", guid.raw}, {"error", e.what()}});
            }
        },
        [ok, done = std::move(done)] {
            if (done) done(*ok);
        });
}

void CharacterStore::erase(ObjectGuid guid, std::function<void(bool)> done) {
    auto ok = std::make_shared<bool>(true);
    db_->post(
        [parts = parts_, guid, ok](db::Database& db) {
            try {
                db::Transaction tx(db);
                for (const auto& part : parts) {
                    if (part.erase) part.erase(db, guid);
                }
                tx.commit();
            } catch (const std::exception& e) {
                *ok = false;
                log::error("character.erase_failed", {{"guid", guid.raw}, {"error", e.what()}});
            }
        },
        [ok, done = std::move(done)] {
            if (done) done(*ok);
        });
}

}  // namespace tf
