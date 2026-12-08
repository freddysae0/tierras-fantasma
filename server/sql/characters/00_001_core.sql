-- Core of the characters database (docs/sistemas/24-persistencia.md).
-- System 02 (personajes) owns this table and extends it with 02_NNN_*.sql.
-- Every other system keeps its per-character data in its own tables
-- (character_<thing>, keyed by guid) and reads/writes them through a
-- CharacterPart (server/src/game/core/character_store.hpp).

CREATE TABLE characters (
    guid        INTEGER PRIMARY KEY AUTOINCREMENT,  -- counter of the player ObjectGuid
    account_id  INTEGER NOT NULL,                   -- auth.account.id (other database: no FK)
    name        TEXT    NOT NULL UNIQUE COLLATE NOCASE,
    race_id     INTEGER NOT NULL,
    class_id    INTEGER NOT NULL,
    gender      INTEGER NOT NULL DEFAULT 0,
    level       INTEGER NOT NULL DEFAULT 1,
    map_id      INTEGER NOT NULL DEFAULT 0,
    position_x  REAL    NOT NULL DEFAULT 0,
    position_y  REAL    NOT NULL DEFAULT 0,
    facing      INTEGER NOT NULL DEFAULT 0,
    created_at  INTEGER NOT NULL,
    last_save_at INTEGER,
    deleted_at  INTEGER                              -- soft delete (unlinked), purged later
);
CREATE INDEX characters_account ON characters(account_id);
