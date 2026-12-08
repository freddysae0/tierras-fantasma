-- Rewards given with ILoot::grant (quests, breaches) that did not fit in the
-- bags while there is no system mail (docs/sistemas/12-botin.md). One row per
-- pending item (item_id > 0) or pending money (item_id = 0). Delivered as soon
-- as there is room; the corpse loot itself lives only in memory.
CREATE TABLE character_loot_pending (
    guid     INTEGER NOT NULL,            -- characters.guid
    item_id  INTEGER NOT NULL DEFAULT 0,  -- item_template entry, 0 = money row
    count    INTEGER NOT NULL DEFAULT 0,
    money    INTEGER NOT NULL DEFAULT 0   -- copper (cornados)
);
CREATE INDEX character_loot_pending_guid ON character_loot_pending(guid);
