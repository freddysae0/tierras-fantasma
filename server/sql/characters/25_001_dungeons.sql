-- System 25 (docs/sistemas/25-mazmorras.md, "Datos"). Copies live in memory
-- only: these rows say who was inside one and how many were opened lately.

-- The copy the character is in. No row = not in a dungeon.
CREATE TABLE character_dungeon (
    guid       INTEGER PRIMARY KEY,  -- characters.guid
    copy_id    INTEGER NOT NULL,     -- never repeats, also after a restart
    dungeon_id INTEGER NOT NULL,
    exit_map   INTEGER NOT NULL,     -- the entrance they used
    exit_x     REAL    NOT NULL,
    exit_y     REAL    NOT NULL
);

-- New copies entered in the last hour (docs/sistemas/20, R25).
CREATE TABLE character_dungeon_entry (
    guid       INTEGER NOT NULL,
    copy_id    INTEGER NOT NULL,
    entered_at INTEGER NOT NULL,     -- unix seconds
    PRIMARY KEY (guid, copy_id)
);
