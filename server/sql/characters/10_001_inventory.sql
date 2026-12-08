-- Inventory and equipment of system 10 (docs/sistemas/10-inventario-y-equipo.md).
-- One row per item a character carries. The item instance itself (durability,
-- binding, creator) belongs to system 09; here only where it is and how many.
--
-- bag = container of the protocol: 0 = the character itself (slots 0-16
-- equipment, 17-20 bags, 21-36 backpack, 37-83 reserved for bank and buyback);
-- 1-4 = the bag equipped in slot 17-20 (slot = position inside that bag).
CREATE TABLE character_inventory (
    item_guid   INTEGER PRIMARY KEY,               -- instance guid (IItems::next_item_guid)
    owner_guid  INTEGER NOT NULL,                  -- characters.guid
    bag         INTEGER NOT NULL CHECK (bag BETWEEN 0 AND 11),
    slot        INTEGER NOT NULL CHECK (slot >= 0 AND (bag <> 0 OR slot <= 83)),
    item_id     INTEGER NOT NULL,                  -- item template (system 09)
    count       INTEGER NOT NULL CHECK (count > 0),
    UNIQUE (owner_guid, bag, slot)
);
CREATE INDEX character_inventory_owner ON character_inventory(owner_guid);
