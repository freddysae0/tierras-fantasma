-- Death state of each character (docs/sistemas/07-muerte-y-resurreccion.md, R14).
-- One row per character that has ever died. Times relative to the game clock
-- are stored as remaining milliseconds; died_at is wall clock (unix seconds),
-- so a corpse left offline for more than 6 minutes comes back as a ghost.
CREATE TABLE character_death (
    guid                     INTEGER PRIMARY KEY,           -- characters.guid
    death_state              INTEGER NOT NULL DEFAULT 0,    -- 0 alive, 1 corpse, 2 ghost
    died_at                  INTEGER NOT NULL DEFAULT 0,    -- unix seconds
    killer_type              INTEGER NOT NULL DEFAULT 0,    -- KillerType
    corpse_map               INTEGER NOT NULL DEFAULT 0,
    corpse_x                 REAL    NOT NULL DEFAULT 0,
    corpse_y                 REAL    NOT NULL DEFAULT 0,
    reclaim_delay_ms         INTEGER NOT NULL DEFAULT 0,    -- remaining PvP reclaim delay
    pvp_deaths_in_window     INTEGER NOT NULL DEFAULT 0,
    pvp_window_remaining_ms  INTEGER NOT NULL DEFAULT 0,
    weakness_remaining_ms    INTEGER NOT NULL DEFAULT 0     -- Debilidad del retorno, paused offline
);
