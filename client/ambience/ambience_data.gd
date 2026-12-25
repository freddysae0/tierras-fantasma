class_name AmbienceData
extends RefCounted
## What each zone and dungeon sounds and looks like (data/ambience.json).

const PATH := "res://data/ambience.json"

static var _data := {}
static var _zones := {}


static func data() -> Dictionary:
	if _data.is_empty():
		_data = JSON.parse_string(FileAccess.get_file_as_string(PATH))
	return _data


## Its family, with what the zone changes of it. A zone that is not in the
## data yet is like the default family.
static func zone(zone_id: int) -> Dictionary:
	if not _zones.has(zone_id):
		var entry: Variant = data()["zones"].get(str(zone_id), data()["default_family"])
		var own: Dictionary = entry if entry is Dictionary else {"family": entry}
		var found: Dictionary = data()["families"][own["family"]].duplicate()
		found.merge(own, true)
		_zones[zone_id] = found
	return _zones[zone_id]


static func dungeon(dungeon_id: int) -> Dictionary:
	return data()["dungeons"].get(str(dungeon_id), data()["dungeon_default"])
