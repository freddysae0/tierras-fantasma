-- System 17 (docs/sistemas/17-mundo-zonas-y-viaje.md, "Lugares con nombre").
-- Named places the character has been to: the map shows them.
CREATE TABLE character_place (
    guid          INTEGER NOT NULL,         -- characters.guid
    poi_id        INTEGER NOT NULL,         -- point of interest of system 22
    discovered_at INTEGER NOT NULL,         -- unix seconds
    PRIMARY KEY (guid, poi_id)
);
