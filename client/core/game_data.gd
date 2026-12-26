class_name GameData
extends RefCounted
## Read-only game content shared with the server (shared/data/, copied to
## client/data/ by tools/protocol/gen.py). The client uses it to draw the
## interface; the server checks everything again.

const CHARACTERS_PATH := "res://data/characters.json"

const FACTION_SEAL := 1
const FACTION_VEIL := 2
const APPEARANCE_SLOTS: Array[String] = ["body_type", "skin_tone", "head", "hair_style", "hair_color", "beard"]

static var _characters: Dictionary = {}


static func characters() -> Dictionary:
	if _characters.is_empty():
		var parsed: Variant = JSON.parse_string(FileAccess.get_file_as_string(CHARACTERS_PATH))
		assert(typeof(parsed) == TYPE_DICTIONARY, "Cannot read %s" % CHARACTERS_PATH)
		_characters = parsed
	return _characters


static func races() -> Array:
	return characters()["races"]


static func classes() -> Array:
	return characters()["classes"]


static func race(race_id: int) -> Dictionary:
	for entry in races():
		if int(entry["race_id"]) == race_id:
			return entry
	return {}


static func klass(class_id: int) -> Dictionary:
	for entry in classes():
		if int(entry["class_id"]) == class_id:
			return entry
	return {}


static func faction_of(race_id: int) -> int:
	return int(race(race_id).get("faction", 0))


static func faction_name(faction: int) -> String:
	for entry in characters()["factions"]:
		if int(entry["faction"]) == faction:
			return entry["name"]
	return ""


## «del Sello»: in Spanish «de» and «el» are written as one word.
static func of_faction(faction: int) -> String:
	return ("de " + faction_name(faction)).replace("de El ", "del ")


static func races_of_faction(faction: int) -> Array:
	return races().filter(func(r: Dictionary) -> bool: return int(r["faction"]) == faction)


## The lore reason a race can be a class, or "" if it cannot.
static func class_reason(race_id: int, class_id: int) -> String:
	for entry in characters()["race_class_allowed"]:
		if int(entry["race_id"]) == race_id and int(entry["class_id"]) == class_id:
			return entry["reason"]
	return ""


static func is_allowed(race_id: int, class_id: int) -> bool:
	return class_reason(race_id, class_id) != "" and bool(klass(class_id).get("enabled", false))


## Number of options of an appearance slot for a race (0 .. n-1).
static func appearance_options(race_id: int, slot: String) -> int:
	return int(race(race_id).get("appearance", {}).get(slot, 1))
