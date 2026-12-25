-- System 06 · Cooldowns of more than 30 s kept when leaving (05, decision 20).
-- Saved by the CharacterPart "s06_spells" (server/src/game/systems/s06_spells/store.cpp).
CREATE TABLE character_cooldown (
    character_guid INTEGER NOT NULL,
    kind           TEXT    NOT NULL CHECK (kind IN ('SPELL', 'CATEGORY')),
    id             INTEGER NOT NULL,   -- spell_id, or the category shared by several spells (potions)
    ready_at       INTEGER NOT NULL,   -- real time (unix seconds): it also runs while offline
    PRIMARY KEY (character_guid, kind, id)
);
