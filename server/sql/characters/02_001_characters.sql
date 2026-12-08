-- System 02 (docs/sistemas/02-personajes.md, "Datos"): completes the core
-- characters table and adds per-account metadata.

-- Comparison key of the name (R11): lower case, no accents. The unique index
-- decides who wins when two players create the same name at once (R13).
-- (Rows without a key, like the ones the test harness inserts, are allowed.)
ALTER TABLE characters ADD COLUMN name_key TEXT;
CREATE UNIQUE INDEX characters_name_key ON characters(name_key);

ALTER TABLE characters ADD COLUMN faction INTEGER NOT NULL DEFAULT 0;   -- 1 Sello, 2 Velo (from the race)
-- LPC appearance (one index per layer).
ALTER TABLE characters ADD COLUMN body_type INTEGER NOT NULL DEFAULT 0;
ALTER TABLE characters ADD COLUMN skin_tone INTEGER NOT NULL DEFAULT 0;
ALTER TABLE characters ADD COLUMN head INTEGER NOT NULL DEFAULT 0;
ALTER TABLE characters ADD COLUMN hair_style INTEGER NOT NULL DEFAULT 0;
ALTER TABLE characters ADD COLUMN hair_color INTEGER NOT NULL DEFAULT 0;
ALTER TABLE characters ADD COLUMN beard INTEGER NOT NULL DEFAULT 0;     -- 0 = no beard

ALTER TABLE characters ADD COLUMN zone_id INTEGER NOT NULL DEFAULT 0;   -- for the character list
-- at_login mask (WoW values where they apply): 1 rename, 32 first login.
ALTER TABLE characters ADD COLUMN at_login INTEGER NOT NULL DEFAULT 0;
-- 1 active, 2 deleted (recoverable until purge_at, then purged: R19-R21).
ALTER TABLE characters ADD COLUMN state INTEGER NOT NULL DEFAULT 1;
ALTER TABLE characters ADD COLUMN purge_at INTEGER;
ALTER TABLE characters ADD COLUMN list_order INTEGER;                   -- order chosen by the player
ALTER TABLE characters ADD COLUMN online INTEGER NOT NULL DEFAULT 0;
ALTER TABLE characters ADD COLUMN last_login_at INTEGER;
ALTER TABLE characters ADD COLUMN logout_at INTEGER;
ALTER TABLE characters ADD COLUMN played_total_s INTEGER NOT NULL DEFAULT 0;
ALTER TABLE characters ADD COLUMN is_logout_resting INTEGER NOT NULL DEFAULT 0;
-- Every save increases it; an older save never overwrites a newer one (R51).
ALTER TABLE characters ADD COLUMN save_revision INTEGER NOT NULL DEFAULT 0;

CREATE INDEX characters_purge ON characters(state, purge_at);

-- Per account and realm: last character used (preselected in the list, R2)
-- and the creation window of R15.
CREATE TABLE account_character_meta (
    account_id              INTEGER PRIMARY KEY,
    last_character_guid     INTEGER NOT NULL DEFAULT 0,
    creations_window_start  INTEGER NOT NULL DEFAULT 0,
    creations_in_window     INTEGER NOT NULL DEFAULT 0
);
