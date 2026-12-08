// Loading and saving characters across systems (docs/sistemas/24-persistencia.md).
//
// Like LoginQueryHolder + Player::SaveToDB in the WoW emulators, but split by
// system: each system registers a CharacterPart that knows how to read and
// write *its own* tables. The store runs every part in one job on the DB worker
// and applies the results on the world thread:
//
//   load:  [worker]  part.load(db, guid)  -> returns an Apply closure (plain data captured)
//          [world]   apply(player)         -> fills the system's component
//   save:  [world]   part.snapshot(player) -> returns a Write closure (copies of the values)
//          [worker]  write(db)             -> all parts in ONE transaction
//
// Closures never capture Player& across threads: only copied data.
#pragma once

#include "common/db/db_worker.hpp"
#include "game/core/entity.hpp"

#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace tf {

struct CharacterPart {
    using Apply = std::function<void(Player&)>;
    using Write = std::function<void(db::Database&)>;

    std::string name;  // system folder, e.g. "s10_inventory" (for logs)
    std::function<Apply(db::Database&, ObjectGuid)> load;
    std::function<Write(const Player&)> snapshot;
    // Optional: delete this system's rows when a character is deleted.
    std::function<void(db::Database&, ObjectGuid)> erase;
};

class CharacterStore {
public:
    explicit CharacterStore(db::DbWorker* characters_db) : db_(characters_db) {}

    void add_part(CharacterPart part) { parts_.push_back(std::move(part)); }
    const std::vector<CharacterPart>& parts() const { return parts_; }

    // Runs every part's load for `guid`; `done` receives the closures to apply
    // to the Player once it exists (on the world thread). ok=false on error.
    void load(ObjectGuid guid, std::function<void(bool ok, std::vector<CharacterPart::Apply>)> done);

    // Snapshots every part now and writes them in one transaction.
    void save(const Player& player, std::function<void(bool ok)> done = {});

    // Deletes the rows of every part (used by 02 when deleting a character).
    void erase(ObjectGuid guid, std::function<void(bool ok)> done = {});

private:
    db::DbWorker* db_;
    std::vector<CharacterPart> parts_;
};

}  // namespace tf
