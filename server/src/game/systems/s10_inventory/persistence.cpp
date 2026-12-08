#include "game/systems/s10_inventory/persistence.hpp"

#include "game/systems/s10_inventory/inventory.hpp"

namespace tf::s10 {

namespace {

// characters.guid is the counter of the player ObjectGuid.
std::int64_t owner_of(ObjectGuid guid) { return static_cast<std::int64_t>(guid.counter()); }

}  // namespace

CharacterPart make_character_part() {
    CharacterPart part;
    part.name = "s10_inventory";

    part.load = [](db::Database& db, ObjectGuid guid) -> CharacterPart::Apply {
        Slots slots;
        auto rows = db.prepare("SELECT bag, slot, item_guid, item_id, count FROM character_inventory WHERE owner_guid = ?1");
        rows.bind(1, owner_of(guid));
        while (rows.step()) {
            const SlotKey key{static_cast<std::uint8_t>(rows.column_int(0)), static_cast<std::uint8_t>(rows.column_int(1))};
            slots[key] = {static_cast<std::uint64_t>(rows.column_int(2)), static_cast<std::uint32_t>(rows.column_int(3)),
                          static_cast<std::uint32_t>(rows.column_int(4))};
        }
        return [slots = std::move(slots)](Player& player) { player.get_or_add<InventoryState>().slots = slots; };
    };

    part.snapshot = [](const Player& player) -> CharacterPart::Write {
        const auto* state = player.get<InventoryState>();
        Slots slots = state ? state->slots : Slots{};
        return [owner = owner_of(player.guid()), slots = std::move(slots)](db::Database& db) {
            db.prepare("DELETE FROM character_inventory WHERE owner_guid = ?1").bind(1, owner).run();
            auto insert = db.prepare(
                "INSERT INTO character_inventory (item_guid, owner_guid, bag, slot, item_id, count)"
                " VALUES (?1, ?2, ?3, ?4, ?5, ?6)");
            for (const auto& [key, stack] : slots) {
                insert.bind(1, static_cast<std::int64_t>(stack.guid))
                    .bind(2, owner)
                    .bind(3, static_cast<int>(key.container))
                    .bind(4, static_cast<int>(key.slot))
                    .bind(5, stack.item_id)
                    .bind(6, stack.count);
                insert.run();
                insert.reset();
            }
        };
    };

    part.erase = [](db::Database& db, ObjectGuid guid) {
        db.prepare("DELETE FROM character_inventory WHERE owner_guid = ?1").bind(1, owner_of(guid)).run();
    };
    return part;
}

}  // namespace tf::s10
