-- System 04 (docs/sistemas/04-experiencia-y-niveles.md, "Datos"). The level
-- stays in characters.level (02 saves it); XP inside the level and the rested
-- reserve live here, read and written by the CharacterPart of s04_experience.
CREATE TABLE character_experience (
    guid            INTEGER PRIMARY KEY,           -- characters.guid
    xp              INTEGER NOT NULL DEFAULT 0,    -- XP inside the current level
    rest_xp         INTEGER NOT NULL DEFAULT 0,    -- rested reserve
    rest_state      INTEGER NOT NULL DEFAULT 0,    -- 0 outside a rest area, 1 in an inn or capital
    rest_updated_at INTEGER NOT NULL DEFAULT 0     -- unix seconds of the last rest calculation
);

-- One row per region discovered (R7): exploration XP is given once.
CREATE TABLE character_exploration (
    guid          INTEGER NOT NULL,
    region_id     INTEGER NOT NULL,
    discovered_at INTEGER NOT NULL,
    PRIMARY KEY (guid, region_id)
);
