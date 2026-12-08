-- Core of the auth database (docs/sistemas/23-protocolo-de-red.md, 24-persistencia.md).
-- System 01 (cuentas y acceso) extends these tables with its own migrations
-- (01_NNN_*.sql): bans, suspensions, access levels, recovery, RGPD.

CREATE TABLE account (
    id            INTEGER PRIMARY KEY AUTOINCREMENT,
    username      TEXT    NOT NULL UNIQUE COLLATE NOCASE,
    password_hash TEXT    NOT NULL,              -- Argon2id in PHC format
    access_level  INTEGER NOT NULL DEFAULT 0,    -- 0 player, 1 moderator, 2 GM, 3 administrator
    created_at    INTEGER NOT NULL,              -- unix seconds, UTC
    last_login_at INTEGER
);

-- Login sessions of the HTTPS API (Authorization: Bearer <token>).
-- Only the SHA-256 of the token is stored.
CREATE TABLE auth_session (
    token_hash   TEXT    PRIMARY KEY,
    account_id   INTEGER NOT NULL REFERENCES account(id) ON DELETE CASCADE,
    created_at   INTEGER NOT NULL,
    last_seen_at INTEGER NOT NULL,
    expires_at   INTEGER NOT NULL
);
CREATE INDEX auth_session_account ON auth_session(account_id);

CREATE TABLE realmlist (
    id                   INTEGER PRIMARY KEY,
    name                 TEXT    NOT NULL UNIQUE,
    address              TEXT    NOT NULL,
    port                 INTEGER NOT NULL,
    allowed_access_level INTEGER NOT NULL DEFAULT 0,
    online               INTEGER NOT NULL DEFAULT 0,
    population           REAL    NOT NULL DEFAULT 0
);

-- One-use tickets to enter a realm (the "session key" of WoW, but single use).
-- The worldserver consumes them with UPDATE ... WHERE used_at IS NULL.
CREATE TABLE realm_ticket (
    ticket_hash TEXT    PRIMARY KEY,             -- sha256 hex of the 64-char hex ticket
    account_id  INTEGER NOT NULL REFERENCES account(id) ON DELETE CASCADE,
    realm_id    INTEGER NOT NULL REFERENCES realmlist(id),
    created_at  INTEGER NOT NULL,
    expires_at  INTEGER NOT NULL,
    used_at     INTEGER
);
CREATE INDEX realm_ticket_expires ON realm_ticket(expires_at);
