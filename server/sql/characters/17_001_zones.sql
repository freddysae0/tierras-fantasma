-- System 17 (docs/sistemas/17-mundo-zonas-y-viaje.md, "Datos"). Read and
-- written by the CharacterPart of s17_zones. Discovered regions go to
-- character_exploration, which system 04 creates (04_001_experience.sql):
-- 17 only adds rows there (INSERT OR IGNORE).

-- Last zone of the character (ZoneChanged is published when it changes).
CREATE TABLE character_zone (
    guid     INTEGER PRIMARY KEY,           -- characters.guid
    zone_id  INTEGER NOT NULL DEFAULT 0
);

-- Insignia de hogar (R16-R19). No row = bound to the start location of the race.
CREATE TABLE character_homebind (
    guid            INTEGER PRIMARY KEY,    -- characters.guid
    bound           INTEGER NOT NULL DEFAULT 0,  -- 1 = map_id/x/y are a bind point
    map_id          INTEGER NOT NULL DEFAULT 0,
    position_x      REAL    NOT NULL DEFAULT 0,
    position_y      REAL    NOT NULL DEFAULT 0,
    zone_id         INTEGER NOT NULL DEFAULT 0,
    hearth_ready_at INTEGER NOT NULL DEFAULT 0   -- unix seconds: the cooldown runs offline too
);

-- Casas de postas the character knows (WoW: characters.taximask).
CREATE TABLE character_taxi_node (
    guid          INTEGER NOT NULL,
    node_id       INTEGER NOT NULL,         -- poi_id of system 22
    discovered_at INTEGER NOT NULL,
    PRIMARY KEY (guid, node_id)
);
