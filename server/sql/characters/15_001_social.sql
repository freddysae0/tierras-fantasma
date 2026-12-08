-- System 15 (docs/sistemas/15-social-grupos-y-hermandades.md, "Datos").

-- Friends and ignored in one table, like character_social in WoW.
CREATE TABLE character_social (
    character_guid        INTEGER NOT NULL,           -- owner of the list
    other_character_guid  INTEGER NOT NULL,           -- friend or ignored
    flags                 INTEGER NOT NULL,           -- bit 0 friend, bit 1 ignored
    note                  TEXT    NOT NULL DEFAULT '',-- friends only, seen only by its author (R8)
    created_at            INTEGER NOT NULL,
    PRIMARY KEY (character_guid, other_character_guid)
);
CREATE INDEX character_social_other ON character_social(other_character_guid);

CREATE TABLE character_social_settings (
    character_guid  INTEGER PRIMARY KEY,
    appear_offline  INTEGER NOT NULL DEFAULT 0       -- R6
);

-- Groups survive disconnections and restarts (R19). "groups" is an SQL
-- keyword, hence the prefix.
CREATE TABLE social_group (
    group_id               INTEGER PRIMARY KEY,
    leader_character_guid  INTEGER NOT NULL,
    loot_method            INTEGER NOT NULL DEFAULT 0, -- LootMethod (opcodes.json)
    loot_threshold         INTEGER NOT NULL DEFAULT 2,
    master_looter_guid     INTEGER NOT NULL DEFAULT 0,
    created_at             INTEGER NOT NULL
);

CREATE TABLE social_group_member (
    group_id        INTEGER NOT NULL,
    character_guid  INTEGER NOT NULL UNIQUE,           -- one group per character
    join_order      INTEGER NOT NULL,                  -- seniority (R17)
    joined_at       INTEGER NOT NULL,
    PRIMARY KEY (group_id, character_guid)
);

CREATE TABLE guild (
    guild_id               INTEGER PRIMARY KEY,
    name                   TEXT    NOT NULL,
    name_normalized        TEXT    NOT NULL UNIQUE,    -- lower case, no accents (R29)
    faction_id             INTEGER NOT NULL,
    leader_character_guid  INTEGER NOT NULL,
    motd                   TEXT    NOT NULL DEFAULT '',
    info                   TEXT    NOT NULL DEFAULT '', -- later
    created_at             INTEGER NOT NULL,
    rename_required        INTEGER NOT NULL DEFAULT 0,  -- R42, later
    bank_money             INTEGER NOT NULL DEFAULT 0   -- reserved for the bank
);

CREATE TABLE guild_rank (
    guild_id            INTEGER NOT NULL,
    rank_id             INTEGER NOT NULL,              -- 0 = guild master
    name                TEXT    NOT NULL,
    rights              INTEGER NOT NULL,              -- GuildRight bits
    bank_money_per_day  INTEGER NOT NULL DEFAULT 0,    -- reserved
    PRIMARY KEY (guild_id, rank_id)
);

CREATE TABLE guild_member (
    guild_id        INTEGER NOT NULL,
    character_guid  INTEGER PRIMARY KEY,               -- one guild per character
    rank_id         INTEGER NOT NULL,
    public_note     TEXT    NOT NULL DEFAULT '',       -- later
    officer_note    TEXT    NOT NULL DEFAULT '',       -- later
    joined_at       INTEGER NOT NULL
);
CREATE INDEX guild_member_guild ON guild_member(guild_id);

-- R34: after leaving or being removed, no new guild until can_join_at.
CREATE TABLE guild_cooldown (
    character_guid  INTEGER PRIMARY KEY,
    can_join_at     INTEGER NOT NULL
);
