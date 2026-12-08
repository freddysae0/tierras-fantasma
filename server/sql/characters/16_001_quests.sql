-- System 16 · Misiones y reputación (docs/sistemas/16-misiones-y-reputacion.md).
-- Per-character state, read and written by the CharacterPart "s16_quests".

-- The quest log (at most Quests.LogSize entries per character).
CREATE TABLE character_quest (
    character_guid INTEGER NOT NULL,
    quest_id       INTEGER NOT NULL,
    status         TEXT    NOT NULL,            -- incomplete | complete | failed
    accepted_at    INTEGER NOT NULL,
    expires_at     INTEGER,                     -- time limit or end of the Breach cycle (unix s)
    cycle_id       INTEGER,                     -- Breach tasks only
    slot           INTEGER NOT NULL,            -- position in the log
    PRIMARY KEY (character_guid, quest_id)
);

CREATE TABLE character_quest_objective (
    character_guid INTEGER NOT NULL,
    quest_id       INTEGER NOT NULL,
    idx            INTEGER NOT NULL,            -- 0-3
    progress       INTEGER NOT NULL,
    PRIMARY KEY (character_guid, quest_id, idx)
);

-- Quests turned in, forever (R27).
CREATE TABLE character_quest_rewarded (
    character_guid INTEGER NOT NULL,
    quest_id       INTEGER NOT NULL,
    rewarded_at    INTEGER NOT NULL,
    PRIMARY KEY (character_guid, quest_id)
);

-- Daily quests turned in; rows older than the last daily reset are ignored.
CREATE TABLE character_quest_daily (
    character_guid INTEGER NOT NULL,
    quest_id       INTEGER NOT NULL,
    completed_at   INTEGER NOT NULL,
    PRIMARY KEY (character_guid, quest_id)
);

-- Breach tasks turned in per cycle (R30).
CREATE TABLE character_brecha_task_count (
    character_guid INTEGER NOT NULL,
    cycle_id       INTEGER NOT NULL,
    completed      INTEGER NOT NULL,
    PRIMARY KEY (character_guid, cycle_id)
);

CREATE TABLE character_reputation (
    character_guid INTEGER NOT NULL,
    faction_id     INTEGER NOT NULL,
    standing       INTEGER NOT NULL,
    flags          INTEGER NOT NULL DEFAULT 1,  -- 1 visible, 2 watched
    PRIMARY KEY (character_guid, faction_id)
);

-- Preparation earned by each side for each Breach in a cycle (R33): read by 18.
CREATE TABLE brecha_preparation (
    cycle_id  INTEGER NOT NULL,
    brecha_id INTEGER NOT NULL,
    side      INTEGER NOT NULL,                 -- 1 Sello, 2 Velo
    points    REAL    NOT NULL,                 -- percent of the base attack/defence, capped
    PRIMARY KEY (cycle_id, brecha_id, side)
);
