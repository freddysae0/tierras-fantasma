-- Purge of deleted characters (docs/sistemas/24-persistencia.md, R16-R18).
-- System 02 marks a character as deleted with characters.deleted_at; system 24
-- adds it here with its purge_at (deleted_at + CharDelete.KeepDays days) the
-- first time it sees it, and purges it for good when purge_at has passed.
-- Changing CharDelete.KeepDays later does not move deadlines already given.

CREATE TABLE character_purge (
    guid       INTEGER PRIMARY KEY,   -- characters.guid
    deleted_at INTEGER NOT NULL,      -- unix seconds, UTC (copy of characters.deleted_at)
    purge_at   INTEGER NOT NULL       -- unix seconds, UTC
);
CREATE INDEX character_purge_due ON character_purge(purge_at);
