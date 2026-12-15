class_name WalkCycle
extends RefCounted
## How far each drawing goes in one whole walk cycle (data/strides.json). The
## frame depends on the pixels walked, not on the time, so the feet keep up
## with the ground at any speed: walking, running, swimming or chasing.

const DATA_PATH := "res://data/strides.json"
static var _data := {}


static func data() -> Dictionary:
	if _data.is_empty():
		_data = JSON.parse_string(FileAccess.get_file_as_string(DATA_PATH))
	return _data


## Pixels per cycle of the LPC characters.
static func character_pixels() -> float:
	return data()["character"]


## Whether a creature's drawing is in the list (its variants, "mob.wolf@white", share it).
static func knows(art: String) -> bool:
	return data()["mobs"].has(art.get_slice("@", 0))


## Pixels per cycle of a creature's drawing, [param cell] pixels wide.
static func pixels_for(art: String, cell: int) -> float:
	return data()["mobs"].get(art.get_slice("@", 0), data()["by_cell"].get(str(cell), cell / 2.0))


## Frame (from 0) of a cycle of [param frames] after walking [param walked] pixels.
static func frame(walked: float, pixels_per_cycle: float, frames: int) -> int:
	return int(walked / pixels_per_cycle * frames) % frames
