// Persistent GUIDs per type (docs/sistemas/24-persistencia.md, R14-R15), like
// ObjectMgr::SetHighestGuids in the WoW emulators.
//
// Objects that are saved (items, corpses...) need a counter that never repeats
// a guid already in the database, even after a restart. Each system declares,
// in install(), which columns hold guids of a type:
//
//     world.guids().add_source(GuidType::item, "character_inventory", "item_guid");
//
// and the generator starts after the highest value of all of them. Then:
//
//     const ObjectGuid guid = world.guids().next(GuidType::item);
//
// Players do not use it: their guid is the AUTOINCREMENT of characters.guid.
// Creatures and other runtime-only entities use World::next_counter().
// World thread only. add_source() reads the database directly, so call it at
// startup (install), never from the tick.
#pragma once

#include "common/db/database.hpp"
#include "game/core/entity.hpp"

#include <cstdint>
#include <string>
#include <unordered_map>

namespace tf {

class GuidGenerator {
public:
    explicit GuidGenerator(db::Database* db) : db_(db) {}

    // Raises the counter of `type` to MAX(column) of `table`. False (logged)
    // if the names are not plain identifiers or the query fails.
    bool add_source(GuidType type, const std::string& table, const std::string& column);

    // The next guid of `type` (counters start at 1).
    ObjectGuid next(GuidType type);

    // Highest counter handed out or seen in the database (0 = none).
    std::uint64_t highest(GuidType type) const;

private:
    db::Database* db_;
    std::unordered_map<std::uint8_t, std::uint64_t> highest_;
};

}  // namespace tf
