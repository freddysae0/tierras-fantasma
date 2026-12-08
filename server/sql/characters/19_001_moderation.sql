-- System 19 · GM y moderación (docs/sistemas/19-gm-y-moderacion.md, "Datos").

-- Help tickets (R18-R24). Kept in memory by the worldserver while open.
CREATE TABLE gm_ticket (
    id                     INTEGER PRIMARY KEY,
    character_guid         INTEGER NOT NULL,          -- characters.guid of who opened it (system tickets: the reported one)
    opened_by_system       INTEGER NOT NULL DEFAULT 0,
    account_id             INTEGER NOT NULL,
    category               TEXT    NOT NULL,          -- atascado, error, acoso, trampas, cuenta, peligro_para_menor, otro, auto_report
    priority               INTEGER NOT NULL,
    text                   TEXT    NOT NULL,
    map_id                 INTEGER NOT NULL DEFAULT 0,
    pos_x                  REAL    NOT NULL DEFAULT 0,
    pos_y                  REAL    NOT NULL DEFAULT 0,
    status                 INTEGER NOT NULL,          -- GmTicketStatus: 0 open, 1 assigned, 2 answered, 3 escalated, 4 closed
    assigned_to_account_id INTEGER,
    gm_response            TEXT,                      -- the player sees it
    response_delivered     INTEGER NOT NULL DEFAULT 0,
    internal_comment       TEXT,                      -- GMs only (R23)
    need_more_help         INTEGER NOT NULL DEFAULT 0,
    view_count             INTEGER NOT NULL DEFAULT 0,
    created_at             INTEGER NOT NULL,
    updated_at             INTEGER NOT NULL,
    closed_at              INTEGER,
    first_response_at      INTEGER,
    hold_evidence_until    INTEGER                    -- R24: chat evidence kept until then
);
CREATE INDEX gm_ticket_status ON gm_ticket(status);
CREATE INDEX gm_ticket_account ON gm_ticket(account_id, created_at);

-- Reports of players outside the chat (CMSG_REPORT_PLAYER). Chat messages are
-- reported with 14's CMSG_CHAT_REPORT.
CREATE TABLE player_report (
    id                       INTEGER PRIMARY KEY AUTOINCREMENT,
    reporter_character_guid  INTEGER NOT NULL,       -- characters.guid
    reporter_account_id      INTEGER NOT NULL,
    reported_character_guid  INTEGER NOT NULL,
    reported_account_id      INTEGER NOT NULL,
    category                 INTEGER NOT NULL,       -- ReportCategory
    comment                  TEXT    NOT NULL DEFAULT '',
    ticket_id                INTEGER,                -- system ticket it opened, if any
    created_at               INTEGER NOT NULL
);
CREATE INDEX player_report_reported ON player_report(reported_character_guid, created_at);

-- GM state of a character (.gm, .gm visible, .congelar, .volver).
CREATE TABLE character_gm_state (
    character_guid INTEGER PRIMARY KEY,
    gm_mode        INTEGER NOT NULL DEFAULT 0,
    gm_visible     INTEGER NOT NULL DEFAULT 1,
    frozen         INTEGER NOT NULL DEFAULT 0,
    return_map     INTEGER,
    return_x       REAL,
    return_y       REAL
);
