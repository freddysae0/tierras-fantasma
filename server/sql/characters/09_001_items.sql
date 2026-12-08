-- System 09 · Objetos (docs/sistemas/09-objetos.md, "Datos").
-- item_instance keeps the state of every real item; where it is (bag, slot)
-- is system 10's character_inventory, keyed by item_guid.

-- Guid blocks reserved before use (R3, R4). Shared on purpose: mail, auction...
-- can add their own `kind` row.
CREATE TABLE IF NOT EXISTS guid_allocator (
    kind       TEXT    PRIMARY KEY,
    next_free  INTEGER NOT NULL CHECK (next_free >= 1)
);

CREATE TABLE item_instance (
    guid               INTEGER PRIMARY KEY,                -- never reused
    entry              INTEGER NOT NULL,                   -- s09_items/items.json
    owner_guid         INTEGER NOT NULL,                   -- characters.guid
    location           INTEGER NOT NULL DEFAULT 1 CHECK (location IN (1, 2, 3, 9)),  -- 1 inventory, 2 mail, 3 auction, 9 deleted
    count              INTEGER NOT NULL DEFAULT 1 CHECK (count >= 1),
    durability         INTEGER NOT NULL DEFAULT 0 CHECK (durability >= 0),
    bound              INTEGER NOT NULL DEFAULT 0,
    charges            INTEGER NOT NULL DEFAULT 0,
    creator_guid       INTEGER,                            -- crafter (characters.guid) or NULL
    blessing_bonus_pct INTEGER NOT NULL DEFAULT 0,
    enchant_id         INTEGER NOT NULL DEFAULT 0,         -- v0.3
    gem1               INTEGER NOT NULL DEFAULT 0,         -- v0.3
    gem2               INTEGER NOT NULL DEFAULT 0,
    gem3               INTEGER NOT NULL DEFAULT 0,
    created_source     TEXT    NOT NULL,                   -- same names as item_ledger.reason
    created_at         INTEGER NOT NULL,
    version            INTEGER NOT NULL DEFAULT 0          -- +1 on every change
);
CREATE INDEX item_instance_owner ON item_instance(owner_guid, location);

-- Append-only record of item sources and sinks (R7).
CREATE TABLE item_ledger (
    id              INTEGER PRIMARY KEY AUTOINCREMENT,
    at              INTEGER NOT NULL,
    item_guid       INTEGER NOT NULL,
    entry           INTEGER NOT NULL,
    count           INTEGER NOT NULL,
    character_guid  INTEGER NOT NULL,
    event           TEXT    NOT NULL CHECK (event IN ('CREATE', 'DESTROY', 'TRANSFER', 'SPLIT', 'MERGE')),
    reason          TEXT    NOT NULL,
    correlation_id  INTEGER
);
CREATE INDEX item_ledger_item ON item_ledger(item_guid);
