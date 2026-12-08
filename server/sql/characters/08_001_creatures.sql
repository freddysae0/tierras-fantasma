-- System 08: creatures and NPCs (docs/sistemas/08-criaturas-y-pnj.md, R7).
-- Respawn timers that must survive a restart: rare elites, rares and bosses
-- when they die, and every timer of more than 60 s on an orderly shutdown.
-- Live creatures (position, health, threat, AI state) are memory only.
-- spawn_id is the stable 64-bit id of the spawn point (hash of the world seed,
-- the map, the rule or fixed spawn and its index). respawn_at: Unix seconds (UTC).
CREATE TABLE creature_respawn (
    map        INTEGER NOT NULL,
    spawn_id   INTEGER NOT NULL,
    respawn_at INTEGER NOT NULL,
    rank       INTEGER NOT NULL DEFAULT 0,
    PRIMARY KEY (map, spawn_id)
);
