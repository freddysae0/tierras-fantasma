-- System 13 (docs/sistemas/13-profesiones-y-fabricacion.md, "Datos").
-- Read and written by the CharacterPart of s13_professions.

-- One row per profession the character knows. The limit of 2 primary
-- professions is checked by the server when learning.
CREATE TABLE character_profession (
    guid          INTEGER NOT NULL,   -- characters.guid
    profession_id INTEGER NOT NULL,   -- s13 professions.json
    skill         INTEGER NOT NULL,
    max_skill     INTEGER NOT NULL,
    rank          INTEGER NOT NULL,
    learned_at    INTEGER NOT NULL,
    PRIMARY KEY (guid, profession_id),
    CHECK (skill >= 1 AND skill <= max_skill)
);

CREATE TABLE character_recipe (
    guid       INTEGER NOT NULL,
    recipe_id  INTEGER NOT NULL,
    learned_at INTEGER NOT NULL,
    PRIMARY KEY (guid, recipe_id)
);

-- Gathering energy (decision C1: "Vigor"). It also regenerates offline:
-- on load the server adds the points earned since updated_at.
CREATE TABLE character_vigor (
    guid       INTEGER PRIMARY KEY,
    vigor      INTEGER NOT NULL,
    regen_ms   INTEGER NOT NULL DEFAULT 0,  -- progress towards the next point
    updated_at INTEGER NOT NULL             -- unix seconds
);
