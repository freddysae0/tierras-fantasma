-- The world of 6 continents (odd/tasks/mundo-grande.md, T7). The land under the
-- saved positions is gone, and the regions and points of interest have other
-- numbers: everyone comes back to the city of their race. Levels, bags, money,
-- quests, friends and guilds stay as they were.
-- 90: after every table it touches, also in a new database.

UPDATE characters SET at_login = at_login | 256, map_id = 0;  -- kAtLoginNewWorld (02, R32b)
DELETE FROM character_homebind;
DELETE FROM character_exploration;
DELETE FROM character_taxi_node;
DELETE FROM character_place;
DELETE FROM character_zone;
DELETE FROM character_dungeon;
-- Nobody walks as a ghost to a body in a land that is not there.
UPDATE character_death SET death_state = 0, corpse_map = 0, corpse_x = 0, corpse_y = 0, reclaim_delay_ms = 0;
UPDATE character_stats SET health = 1 WHERE health <= 0;  -- and nobody wakes up alive without life
UPDATE character_gm_state SET return_map = NULL, return_x = NULL, return_y = NULL;
