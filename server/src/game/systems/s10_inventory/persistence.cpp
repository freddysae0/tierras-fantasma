#include "game/systems/s10_inventory/persistence.hpp"

#include "common/log.hpp"
#include "common/metrics.hpp"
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
        // 09 writes at once that an item was used up; the bags are saved later. If the
        // server died in between, the ledger is right and the slot is empty.
        auto rows = db.prepare(
            "SELECT bag, slot, item_guid, item_id, count, EXISTS (SELECT 1 FROM item_instance i JOIN item_ledger l ON l.item_guid = i.guid"
            " WHERE i.guid = c.item_guid AND i.location = 9 AND l.event = 'DESTROY' AND l.reason = 'USE')"
            " FROM character_inventory c WHERE owner_guid = ?1");
        rows.bind(1, owner_of(guid));
        while (rows.step()) {
            if (rows.column_int(5) != 0) {
                log::warn("inventory.spent_item_dropped", {{"guid", rows.column_int(2)}, {"entry", rows.column_int(3)}, {"character_guid", guid.counter()}});
                metrics().increment("inventory_spent_item_dropped_total");
                continue;
            }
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
