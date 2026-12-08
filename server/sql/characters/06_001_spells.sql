-- System 06 · Habilidades, talentos y auras (docs/sistemas/06-habilidades-talentos-y-auras.md).
-- Saved by the CharacterPart "s06_spells" (server/src/game/systems/s06_spells/store.cpp).

-- Spells the character knows (R4). source: CREATE, TRAINER, QUEST, ITEM, GM.
CREATE TABLE character_spell (
    character_guid INTEGER NOT NULL,
    spell_id       INTEGER NOT NULL,
    source         TEXT    NOT NULL,
    learned_at     INTEGER NOT NULL,
    PRIMARY KEY (character_guid, spell_id)
);

-- One chosen option per talent row (R7): row 0-5 = levels 10-60, column 0-2.
CREATE TABLE character_talent (
    character_guid INTEGER NOT NULL,
    talent_row     INTEGER NOT NULL,
    talent_column  INTEGER NOT NULL,
    chosen_at      INTEGER NOT NULL,
    PRIMARY KEY (character_guid, talent_row)
);

-- Auras kept across sessions (R19): time left paused while offline, and the
-- values computed when they were applied (decision 9).
CREATE TABLE character_aura (
    character_guid INTEGER NOT NULL,
    caster_guid    INTEGER NOT NULL,
    spell_id       INTEGER NOT NULL,
    stacks         INTEGER NOT NULL DEFAULT 1,
    remaining_ms   INTEGER NOT NULL,
    amount0        INTEGER NOT NULL DEFAULT 0,
    amount1        INTEGER NOT NULL DEFAULT 0,
    amount2        INTEGER NOT NULL DEFAULT 0,
    applied_at     INTEGER NOT NULL,
    PRIMARY KEY (character_guid, caster_guid, spell_id)
);
