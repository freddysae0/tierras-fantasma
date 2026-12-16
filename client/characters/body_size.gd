class_name BodySize
extends RefCounted
## How tall and wide each drawing is (data/body_sizes.json): where its name
## goes, and where its face is, so no other name covers it.

const DATA_PATH := "res://data/body_sizes.json"
## LPC characters, with any hair.
const CHARACTER := Vector2(24, 50)
static var _data := {}


## Width and height in pixels of a creature's drawing. [param cell]: the side
## of its cell, for a drawing that is not in the list yet.
static func of_mob(art: String, cell: int) -> Vector2:
	var size: Array = _read()["mobs"].get(art.get_slice("@", 0), [cell * 0.75, cell * 0.75])
	return Vector2(size[1], size[0])


## Whether a creature has the body of a person, and so stands in the water as one.
static func is_person(art: String) -> bool:
	return _read()["people"].has(art.get_slice("@", 0))


static func _read() -> Dictionary:
	if _data.is_empty():
		_data = JSON.parse_string(FileAccess.get_file_as_string(DATA_PATH))
	return _data
