-- System 19 · GM y moderación (docs/sistemas/19-gm-y-moderacion.md, "Datos").
-- Bans, suspensions, mutes and gm_action_log belong to 01 (01_001_accounts.sql).
-- Here: the permissions of 19's commands, formal warnings, and the rule that
-- the audit can only grow (R34).

-- Permissions of the commands of 19 (ids 1900+, 01 uses 1-99).
INSERT INTO access_permission (id, name, description) VALUES
    (1900, 'gm.mode',                 'Modo GM (.gm on/off)'),
    (1901, 'gm.visibility',           'Hacerse invisible para los jugadores'),
    (1902, 'gm.help',                 'Ver la ayuda de los comandos'),
    (1903, 'character.summon',        'Traer un personaje junto al GM'),
    (1904, 'character.kick',          'Expulsar a un personaje'),
    (1905, 'character.freeze',        'Congelar a un personaje'),
    (1906, 'character.info',          'Ver la información de un jugador'),
    (1907, 'character.revive',        'Resucitar a un personaje'),
    (1908, 'character.give_item',     'Dar objetos'),
    (1909, 'character.give_money',    'Dar moneda'),
    (1910, 'character.give_level',    'Cambiar el nivel de un personaje'),
    (1911, 'account.warn',            'Aviso formal a una cuenta'),
    (1912, 'ticket.manage',           'Gestionar tickets de ayuda'),
    (1913, 'moderation.reports_view', 'Ver los reportes de jugadores'),
    (1914, 'server.announce',         'Anuncio a todo el reino'),
    (1915, 'battle.replay',           'Repetir una batalla sin escribir');

-- Defaults of the command table of 19 (a level includes the lower ones).
-- character.teleport (8) is level 1 in 19 (.ir, .tele), 2 in 01: 19 adds level 1.
INSERT INTO access_level_permission (access_level, permission_id) VALUES
    (1, 8),
    (1, 1900), (1, 1902), (1, 1904), (1, 1905), (1, 1906), (1, 1911), (1, 1912), (1, 1913),
    (2, 1901), (2, 1903), (2, 1907), (2, 1914),
    (3, 1908), (3, 1909), (3, 1910), (3, 1915);

-- Formal warnings (.avisar): first step of the sanction ladder (R27-R29).
CREATE TABLE account_warning (
    id                    INTEGER PRIMARY KEY AUTOINCREMENT,
    account_id            INTEGER NOT NULL,
    created_at            INTEGER NOT NULL,
    issued_by             INTEGER NOT NULL DEFAULT 0,  -- 0 = console
    player_reason         TEXT    NOT NULL,
    internal_note         TEXT    NOT NULL DEFAULT '',
    ticket_id             INTEGER,
    expires_for_ladder_at INTEGER NOT NULL              -- 180 days later (R29)
);
CREATE INDEX account_warning_account ON account_warning(account_id, created_at);

-- R34: the audit only grows. No UPDATE ever; DELETE only of rows older than
-- two years (the purge by age, R35).
CREATE TRIGGER gm_action_log_no_update BEFORE UPDATE ON gm_action_log
BEGIN
    SELECT RAISE(ABORT, 'gm_action_log is append-only');
END;
CREATE TRIGGER gm_action_log_no_delete BEFORE DELETE ON gm_action_log
WHEN OLD.created_at > CAST(strftime('%s', 'now') AS INTEGER) - 63072000
BEGIN
    SELECT RAISE(ABORT, 'gm_action_log is append-only');
END;
