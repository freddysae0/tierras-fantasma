-- System 01 · Cuentas y acceso (docs/sistemas/01-cuentas-y-acceso.md, "Datos").
-- Extends the core account table and adds bans, access levels, permissions,
-- recovery, RGPD and the GM audit. Dates are unix seconds, UTC.
-- IPs and emails used for bans are stored only as keyed BLAKE2b digests (hex).

-- R4, R5, R15, R40: registration declarations, email, deletion.
ALTER TABLE account ADD COLUMN email               TEXT;               -- normalised; NULL = none (optional in v0.1)
ALTER TABLE account ADD COLUMN email_hash          TEXT;               -- keyed digest of the email (R41)
ALTER TABLE account ADD COLUMN locale              TEXT NOT NULL DEFAULT 'es-ES';
ALTER TABLE account ADD COLUMN password_changed_at INTEGER;
ALTER TABLE account ADD COLUMN age_confirmed_at    INTEGER;
ALTER TABLE account ADD COLUMN privacy_version     TEXT;
ALTER TABLE account ADD COLUMN rules_version       TEXT;
ALTER TABLE account ADD COLUMN delete_requested_at INTEGER;            -- R40: deletion scheduled
ALTER TABLE account ADD COLUMN flags               INTEGER NOT NULL DEFAULT 0;
ALTER TABLE account ADD COLUMN last_ip_hash        TEXT;               -- keyed digest, for IP bans (R34)
CREATE UNIQUE INDEX account_email ON account(email) WHERE email IS NOT NULL;

-- R6: accounts created per IP and day.
CREATE TABLE account_registration (
    ip_hash    TEXT    NOT NULL,
    created_at INTEGER NOT NULL
);
CREATE INDEX account_registration_ip ON account_registration(ip_hash, created_at);

-- R36: access level per realm (-1 = every realm). Without a row, account.access_level.
CREATE TABLE account_access (
    account_id   INTEGER NOT NULL REFERENCES account(id) ON DELETE CASCADE,
    realm_id     INTEGER NOT NULL,
    access_level INTEGER NOT NULL,             -- 0 player, 1 moderator, 2 GM, 3 administrator
    granted_by   INTEGER NOT NULL DEFAULT 0,   -- 0 = console
    granted_at   INTEGER NOT NULL,
    comment      TEXT,
    PRIMARY KEY (account_id, realm_id)
);

-- R37: named permissions, the defaults of each level and per-account exceptions.
CREATE TABLE access_permission (
    id          INTEGER PRIMARY KEY,
    name        TEXT    NOT NULL UNIQUE,
    description TEXT    NOT NULL
);
-- A level includes the permissions of the lower levels (access_level <= level).
CREATE TABLE access_level_permission (
    access_level  INTEGER NOT NULL,
    permission_id INTEGER NOT NULL REFERENCES access_permission(id),
    PRIMARY KEY (access_level, permission_id)
);
CREATE TABLE account_permission_override (
    account_id    INTEGER NOT NULL REFERENCES account(id) ON DELETE CASCADE,
    realm_id      INTEGER NOT NULL,             -- -1 = every realm
    permission_id INTEGER NOT NULL REFERENCES access_permission(id),
    granted       INTEGER NOT NULL,             -- 1 grants, 0 denies (deny wins)
    set_by        INTEGER NOT NULL DEFAULT 0,
    set_at        INTEGER NOT NULL,
    PRIMARY KEY (account_id, realm_id, permission_id)
);

-- R31-R33, R41: suspensions (kind 1) and bans (kind 2).
CREATE TABLE account_ban (
    id            INTEGER PRIMARY KEY AUTOINCREMENT,
    account_id    INTEGER,                      -- NULL once the account is deleted (R41)
    email_hash    TEXT,
    kind          INTEGER NOT NULL,             -- 1 suspension, 2 ban
    created_at    INTEGER NOT NULL,
    expires_at    INTEGER,                      -- NULL = permanent
    issued_by     INTEGER NOT NULL DEFAULT 0,   -- 0 = console
    player_reason TEXT    NOT NULL,
    internal_note TEXT    NOT NULL DEFAULT '',
    active        INTEGER NOT NULL DEFAULT 1,
    lifted_by     INTEGER,
    lifted_at     INTEGER
);
CREATE INDEX account_ban_account ON account_ban(account_id, active);
CREATE INDEX account_ban_email ON account_ban(email_hash, active);

-- R34: IP bans by keyed digest, never the IP.
CREATE TABLE ip_ban (
    ip_hash       TEXT    PRIMARY KEY,
    created_at    INTEGER NOT NULL,
    expires_at    INTEGER,                      -- NULL = permanent
    issued_by     INTEGER NOT NULL DEFAULT 0,
    internal_note TEXT    NOT NULL DEFAULT ''
);

-- R35: mutes (no chat).
CREATE TABLE account_mute (
    id            INTEGER PRIMARY KEY AUTOINCREMENT,
    account_id    INTEGER NOT NULL REFERENCES account(id) ON DELETE CASCADE,
    created_at    INTEGER NOT NULL,
    expires_at    INTEGER NOT NULL,
    issued_by     INTEGER NOT NULL DEFAULT 0,
    player_reason TEXT    NOT NULL,
    active        INTEGER NOT NULL DEFAULT 1
);
CREATE INDEX account_mute_account ON account_mute(account_id, active);

-- R43-R44: one-use recovery codes (only their keyed digest).
CREATE TABLE account_recovery (
    id         INTEGER PRIMARY KEY AUTOINCREMENT,
    account_id INTEGER NOT NULL REFERENCES account(id) ON DELETE CASCADE,
    code_hash  TEXT    NOT NULL,
    created_at INTEGER NOT NULL,
    expires_at INTEGER NOT NULL,
    used_at    INTEGER,
    attempts   INTEGER NOT NULL DEFAULT 0
);
CREATE INDEX account_recovery_account ON account_recovery(account_id, created_at);

-- R42: data export requests (an administrator fulfils them in v0.1).
CREATE TABLE data_export_request (
    id           INTEGER PRIMARY KEY AUTOINCREMENT,
    account_id   INTEGER NOT NULL,
    requested_at INTEGER NOT NULL,
    fulfilled_at INTEGER,
    fulfilled_by INTEGER
);

-- R40: accounts whose deletion was executed. Each worldserver (system 02)
-- deletes their characters in its realm and marks the realm as done.
CREATE TABLE account_deletion (
    account_id  INTEGER PRIMARY KEY,
    executed_at INTEGER NOT NULL
);

-- Like realmcharacters of the emulators: filled by system 02 (characters).
CREATE TABLE IF NOT EXISTS realm_characters (
    realm_id   INTEGER NOT NULL,
    account_id INTEGER NOT NULL,
    num_chars  INTEGER NOT NULL DEFAULT 0,
    PRIMARY KEY (realm_id, account_id)
);

-- R39: audit of every privileged action, allowed or denied. Only numeric ids.
CREATE TABLE gm_action_log (
    id                    INTEGER PRIMARY KEY AUTOINCREMENT,
    actor_account_id      INTEGER NOT NULL,     -- 0 = console, -1 = system
    realm_id              INTEGER NOT NULL,     -- -1 = authserver / every realm
    permission            TEXT    NOT NULL,
    target_account_id     INTEGER,
    target_character_guid INTEGER,
    allowed               INTEGER NOT NULL,
    created_at            INTEGER NOT NULL,
    detail                TEXT    NOT NULL DEFAULT ''  -- never personal data
);
CREATE INDEX gm_action_log_actor ON gm_action_log(actor_account_id, created_at);

-- Permission catalogue and level defaults (data, not code). System 19 adds
-- its own permissions with more INSERTs in its migrations.
INSERT INTO access_permission (id, name, description) VALUES
    (1,  'account.mute',           'Silenciar una cuenta (sin chat)'),
    (2,  'account.suspend',        'Suspender una cuenta de 1 hora a 90 días'),
    (3,  'account.ban',            'Banear una cuenta para siempre'),
    (4,  'account.unban',          'Levantar un baneo o una suspensión'),
    (5,  'ip.ban',                 'Banear una IP por su resumen'),
    (6,  'account.sanctions_view', 'Ver el historial de sanciones'),
    (7,  'character.rename_flag',  'Obligar a renombrar un personaje'),
    (8,  'character.teleport',     'Teletransportar personajes'),
    (9,  'access.grant',           'Cambiar niveles de acceso'),
    (10, 'account.export',         'Generar la exportación RGPD de una cuenta');

INSERT INTO access_level_permission (access_level, permission_id) VALUES
    (1, 1), (1, 2), (1, 6),
    (2, 3), (2, 4), (2, 5), (2, 7), (2, 8),
    (3, 9), (3, 10);
