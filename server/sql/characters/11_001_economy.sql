-- System 11 · Moneda, vendedores y comercio (docs/sistemas/11-moneda-vendedores-y-comercio.md, "Datos").
-- Money lives in its own table (characters belongs to 02); the buyback is not
-- stored: it is destroyed on logout (R12).

-- R1: 0 to 999.999 doblas 99 reales 99 cornados, in cornados.
CREATE TABLE character_money (
    character_guid  INTEGER PRIMARY KEY,
    money           INTEGER NOT NULL DEFAULT 0 CHECK (money BETWEEN 0 AND 9999999999)
);

-- R2: append-only record of every change of money.
CREATE TABLE money_ledger (
    id              INTEGER PRIMARY KEY AUTOINCREMENT,
    at              INTEGER NOT NULL,
    character_guid  INTEGER NOT NULL,
    delta           INTEGER NOT NULL,
    balance_after   INTEGER NOT NULL,
    reason          TEXT    NOT NULL,
    correlation_id  INTEGER
);
CREATE INDEX money_ledger_character ON money_ledger(character_guid, at);

-- R13: limited stock survives a restart and is the same for the whole realm.
CREATE TABLE vendor_stock (
    vendor_entry     INTEGER NOT NULL,
    item_entry       INTEGER NOT NULL,
    current_count    INTEGER NOT NULL CHECK (current_count >= 0),
    next_restock_at  INTEGER NOT NULL,  -- unix seconds; 0 = full
    PRIMARY KEY (vendor_entry, item_entry)
);

-- R25: one row per completed (or failed) trade.
CREATE TABLE trade_log (
    trade_id   INTEGER PRIMARY KEY,
    at         INTEGER NOT NULL,
    a_guid     INTEGER NOT NULL,
    b_guid     INTEGER NOT NULL,
    a_money    INTEGER NOT NULL,
    b_money    INTEGER NOT NULL,
    a_items    TEXT    NOT NULL,  -- JSON [[entry, count], ...]
    b_items    TEXT    NOT NULL,
    revision   INTEGER NOT NULL,
    result     TEXT    NOT NULL
);

-- System mail (R26). Player mail (v0.2) reuses these tables.
CREATE TABLE mail (
    id              INTEGER PRIMARY KEY AUTOINCREMENT,
    type            INTEGER NOT NULL,              -- MailType: 0 player, 1 system, 2 auction, 3 battle
    sender_guid     INTEGER NOT NULL DEFAULT 0,    -- 0 = system
    receiver_guid   INTEGER NOT NULL,
    subject         TEXT    NOT NULL,              -- text key for system mail
    body            TEXT    NOT NULL DEFAULT '',
    money           INTEGER NOT NULL DEFAULT 0 CHECK (money BETWEEN 0 AND 9999999999),
    has_items       INTEGER NOT NULL DEFAULT 0,
    deliver_at      INTEGER NOT NULL,
    expire_at       INTEGER NOT NULL,
    returned        INTEGER NOT NULL DEFAULT 0,
    read            INTEGER NOT NULL DEFAULT 0,
    correlation_id  INTEGER
);
CREATE INDEX mail_receiver ON mail(receiver_guid, deliver_at);

-- Attachments by template and count (the inventory contract works that way).
CREATE TABLE mail_items (
    id          INTEGER PRIMARY KEY AUTOINCREMENT,  -- attachment_id
    mail_id     INTEGER NOT NULL REFERENCES mail(id) ON DELETE CASCADE,
    item_entry  INTEGER NOT NULL,
    count       INTEGER NOT NULL CHECK (count >= 1)
);
CREATE INDEX mail_items_mail ON mail_items(mail_id);
