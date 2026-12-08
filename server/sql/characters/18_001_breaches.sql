-- System 18: Brechas and PvP (docs/sistemas/18-brechas-y-jcj.md, "Datos").
-- Factions are stored as integers: 1 = seal (Sello), 2 = veil (Velo).
-- Sides: 0 = attack, 1 = defense. Druid modes: 0 none, 1 attack, 2 defense.
-- Times are Unix seconds (UTC).

-- Live state of each Brecha (rows created from server/data/s18_breaches/brechas.json).
CREATE TABLE brecha (
    brecha_id           INTEGER PRIMARY KEY,
    region_id           INTEGER NOT NULL,
    category_id         INTEGER NOT NULL,
    owner_side          INTEGER NOT NULL,
    owned_since_battle  INTEGER NOT NULL DEFAULT 0,
    grace_until_battle  INTEGER NOT NULL DEFAULT 0,  -- R21
    debuff_value_milli  INTEGER NOT NULL DEFAULT 0,  -- R22 (warlocks)
    debuff_until_battle INTEGER NOT NULL DEFAULT 0
);

-- One row per bell.
CREATE TABLE battle_cycle (
    battle_id       INTEGER PRIMARY KEY,
    bell_at         INTEGER NOT NULL UNIQUE,
    status          TEXT    NOT NULL,          -- open, locked, published
    formula_version INTEGER NOT NULL,
    rng_version     INTEGER NOT NULL,
    world_seed      INTEGER NOT NULL DEFAULT 0,
    locked_at       INTEGER,
    resolved_at     INTEGER,
    duration_ms     INTEGER
);

-- The choice of each character (R5-R10), saved as soon as it is made.
CREATE TABLE battle_choice (
    battle_id      INTEGER NOT NULL,
    character_guid INTEGER NOT NULL,
    account_id     INTEGER NOT NULL,
    brecha_id      INTEGER NOT NULL,
    side           INTEGER NOT NULL,
    druid_mode     INTEGER NOT NULL DEFAULT 0,
    faction        INTEGER NOT NULL,
    level          INTEGER NOT NULL,
    class_id       INTEGER NOT NULL,
    race_id        INTEGER NOT NULL,
    power          INTEGER NOT NULL,           -- refreshed at lock time if online
    chosen_at      INTEGER NOT NULL,
    updated_at     INTEGER NOT NULL,
    PRIMARY KEY (battle_id, character_guid)
);

-- Supplies taken out of the bags while the choice stands (R9).
CREATE TABLE battle_supply (
    battle_id      INTEGER NOT NULL,
    character_guid INTEGER NOT NULL,
    item_id        INTEGER NOT NULL,
    supply_group   TEXT    NOT NULL,
    bonus_milli    INTEGER NOT NULL,
    status         TEXT    NOT NULL,           -- locked, consumed, to_return, returned
    PRIMARY KEY (battle_id, character_guid, item_id)
);

-- Snapshot taken at lock time (R14): the only input of the resolution.
CREATE TABLE battle_snapshot_participant (
    battle_id            INTEGER NOT NULL,
    character_guid       INTEGER NOT NULL,
    brecha_id            INTEGER NOT NULL,
    side                 INTEGER NOT NULL,
    druid_mode           INTEGER NOT NULL,
    level                INTEGER NOT NULL,
    class_id             INTEGER NOT NULL,
    race_id              INTEGER NOT NULL,
    power                INTEGER NOT NULL,
    supplies_bonus_milli INTEGER NOT NULL,
    eligible_rewards     INTEGER NOT NULL,     -- R30
    PRIMARY KEY (battle_id, character_guid)
);

CREATE TABLE battle_snapshot_brecha (
    battle_id       INTEGER NOT NULL,
    brecha_id       INTEGER NOT NULL,
    owner_side      INTEGER NOT NULL,
    category_id     INTEGER NOT NULL,
    fortification   INTEGER NOT NULL,          -- grace included
    debuff_milli    INTEGER NOT NULL,          -- active debuff only
    seed            INTEGER NOT NULL,
    loot_table_win  INTEGER NOT NULL,
    loot_table_loss INTEGER NOT NULL,
    PRIMARY KEY (battle_id, brecha_id)
);

CREATE TABLE battle_result (
    battle_id        INTEGER NOT NULL,
    brecha_id        INTEGER NOT NULL,
    attackers        INTEGER NOT NULL,
    defenders        INTEGER NOT NULL,
    attack_raw       INTEGER NOT NULL,
    defense_raw      INTEGER NOT NULL,
    roll_attack      INTEGER NOT NULL,
    roll_defense     INTEGER NOT NULL,
    attack_final     INTEGER NOT NULL,
    defense_final    INTEGER NOT NULL,
    old_owner        INTEGER NOT NULL,
    new_owner        INTEGER NOT NULL,
    debuff_set_milli INTEGER NOT NULL,
    debuff_cycles    INTEGER NOT NULL,
    PRIMARY KEY (battle_id, brecha_id)
);

-- Rewards; delivered = 1 once given (R18: never twice).
CREATE TABLE battle_participant_result (
    battle_id        INTEGER NOT NULL,
    character_guid   INTEGER NOT NULL,
    brecha_id        INTEGER NOT NULL,
    side             INTEGER NOT NULL,
    contested        INTEGER NOT NULL,
    won              INTEGER NOT NULL,
    fallen           INTEGER NOT NULL,
    eligible         INTEGER NOT NULL,
    level            INTEGER NOT NULL,
    xp_milli         INTEGER NOT NULL,
    honor            INTEGER NOT NULL,
    loot_table       INTEGER NOT NULL,
    loot_seed        INTEGER NOT NULL,
    consume_supplies INTEGER NOT NULL,
    xp               INTEGER NOT NULL DEFAULT 0,  -- filled at delivery
    delivered        INTEGER NOT NULL DEFAULT 0,
    PRIMARY KEY (battle_id, character_guid)
);
CREATE INDEX battle_participant_result_pending ON battle_participant_result(character_guid, delivered);

CREATE TABLE battle_chronicle (
    battle_id         INTEGER PRIMARY KEY,
    generator         TEXT    NOT NULL,        -- template (v0.1), ai (v0.3)
    generator_version INTEGER NOT NULL,
    text              TEXT    NOT NULL,
    created_at        INTEGER NOT NULL
);

CREATE TABLE character_pvp (
    character_guid           INTEGER PRIMARY KEY,
    honor_total              INTEGER NOT NULL DEFAULT 0,
    honor_season             INTEGER NOT NULL DEFAULT 0,
    season_id                INTEGER NOT NULL DEFAULT 0,
    honorable_kills_total    INTEGER NOT NULL DEFAULT 0,
    dishonorable_kills_total INTEGER NOT NULL DEFAULT 0,
    current_rank             INTEGER NOT NULL DEFAULT 0,
    show_in_chronicle        INTEGER NOT NULL DEFAULT 0   -- R32
);

-- World PvP kills of the last days (R40, R43, R44); purged after 7 days.
CREATE TABLE pvp_kill_log (
    id            INTEGER PRIMARY KEY AUTOINCREMENT,
    killer_guid   INTEGER NOT NULL,
    victim_guid   INTEGER NOT NULL,
    killed_at     INTEGER NOT NULL,
    region_id     INTEGER NOT NULL DEFAULT 0,
    honor_awarded INTEGER NOT NULL,
    dr_step       INTEGER NOT NULL
);
CREATE INDEX pvp_kill_log_time ON pvp_kill_log(killed_at);

-- Time in the world, for the minimum participation (R30); purged after 2 days.
CREATE TABLE breach_presence (
    character_guid INTEGER NOT NULL,
    started_at     INTEGER NOT NULL,
    ended_at       INTEGER NOT NULL
);
CREATE INDEX breach_presence_guid ON breach_presence(character_guid, ended_at);
