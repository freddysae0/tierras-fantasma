-- System 20 (progresión extra): achievements, titles, statistics and season
-- leaderboards (docs/sistemas/20-progresion-extra.md, "Datos > characters").
-- All timestamps are unix seconds, UTC.

-- Achievements a character has earned (R4, R5: once per character).
CREATE TABLE character_achievement (
    character_guid INTEGER NOT NULL,
    achievement_id INTEGER NOT NULL,
    earned_at      INTEGER NOT NULL,
    season_id      INTEGER NOT NULL DEFAULT 0,   -- 0 = outside any season
    PRIMARY KEY (character_guid, achievement_id)
);

-- Counter of every criterion with progress (R3: only the server writes it).
CREATE TABLE character_achievement_progress (
    character_guid INTEGER NOT NULL,
    criteria_id    INTEGER NOT NULL,
    counter        INTEGER NOT NULL,
    updated_at     INTEGER NOT NULL,
    PRIMARY KEY (character_guid, criteria_id)
);

-- "First of the realm" achievements (R9): one row per achievement, ever.
CREATE TABLE realm_first (
    achievement_id INTEGER PRIMARY KEY,
    earned_at      INTEGER NOT NULL,
    battle_id      INTEGER                        -- the battle that granted it, if any
);

-- Titles a character owns (R11). A table instead of a bit mask.
CREATE TABLE character_title (
    character_guid INTEGER NOT NULL,
    title_id       INTEGER NOT NULL,
    earned_at      INTEGER NOT NULL,
    source_ref     TEXT    NOT NULL DEFAULT '',   -- e.g. "achievement:12", "season:1", "gm"
    PRIMARY KEY (character_guid, title_id)
);

CREATE TABLE character_active_title (
    character_guid INTEGER PRIMARY KEY,
    title_id       INTEGER,                       -- NULL = no title
    show_in_chat   INTEGER NOT NULL DEFAULT 0
);

-- Leaderboard privacy (R20). faction_side is copied here on save so the
-- leaderboard batch can split by faction without the race data of system 02.
CREATE TABLE character_privacy (
    character_guid          INTEGER PRIMARY KEY,
    hide_from_public_boards INTEGER NOT NULL DEFAULT 1,
    hide_from_ingame_boards INTEGER NOT NULL DEFAULT 0,
    faction_side            INTEGER NOT NULL DEFAULT 0
);

-- Lifetime statistics per character (StatisticId of 20-progression.json).
CREATE TABLE character_stat (
    character_guid INTEGER NOT NULL,
    stat           INTEGER NOT NULL,
    value          INTEGER NOT NULL,
    PRIMARY KEY (character_guid, stat)
);

-- Per-season counters that feed the leaderboards (R16).
CREATE TABLE character_season_stat (
    season_id      INTEGER NOT NULL,
    character_guid INTEGER NOT NULL,
    stat           INTEGER NOT NULL,
    value          INTEGER NOT NULL,
    PRIMARY KEY (season_id, character_guid, stat)
);
CREATE INDEX character_season_stat_board ON character_season_stat(season_id, stat, value);

-- The hourly photo the clients read (R17). faction_side 0 = general board.
-- hidden = 1: a character that chose to hide; only they see their own rank.
CREATE TABLE leaderboard_snapshot (
    season_id      INTEGER NOT NULL,
    board          INTEGER NOT NULL,
    faction_side   INTEGER NOT NULL,
    rank           INTEGER NOT NULL,
    character_guid INTEGER NOT NULL,
    value          INTEGER NOT NULL,
    hidden         INTEGER NOT NULL DEFAULT 0,
    computed_at    INTEGER NOT NULL,
    PRIMARY KEY (season_id, board, faction_side, character_guid)
);

-- Final standings of a closed season (R19).
CREATE TABLE season_final (
    season_id      INTEGER NOT NULL,
    board          INTEGER NOT NULL,
    faction_side   INTEGER NOT NULL,
    rank           INTEGER NOT NULL,
    character_guid INTEGER NOT NULL,
    value          INTEGER NOT NULL,
    PRIMARY KEY (season_id, board, faction_side, character_guid)
);

-- Idempotent season rewards (R19, test 13): one row per season, character and reward.
CREATE TABLE season_reward_delivery (
    season_id      INTEGER NOT NULL,
    character_guid INTEGER NOT NULL,
    reward_index   INTEGER NOT NULL,
    delivered_at   INTEGER NOT NULL,
    PRIMARY KEY (season_id, character_guid, reward_index)
);

CREATE TABLE season_state (
    season_id INTEGER PRIMARY KEY,
    closed_at INTEGER NOT NULL
);
