-- System 03 (docs/sistemas/03-atributos-y-recursos.md): current health and
-- resources of each character. Derived values are never stored: they are
-- recalculated from class, level, race, gear and auras on every login.
CREATE TABLE character_stats (
    guid            INTEGER PRIMARY KEY,         -- characters.guid
    health          INTEGER NOT NULL,
    power           INTEGER NOT NULL,            -- main resource (mana, rage, energy or focus)
    power_secondary INTEGER NOT NULL DEFAULT 0,  -- Ventaja or Temple points
    saved_at        INTEGER NOT NULL             -- unix seconds: offline regeneration on return (R17)
);
