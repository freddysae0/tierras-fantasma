class_name SpellSounds
extends RefCounted
## What each spell sounds like when it is not just its school
## (data/spell_sounds.json): the sound of its class and that of its effects.

const DATA := "res://data/spell_sounds.json"

static var _data := {}
static var _auras := {}  # spell_id -> [sound, group]
static var _lists := {}  # "dots", "heals", "heal_ticks" -> {spell_id: true}


static func data() -> Dictionary:
	if _data.is_empty():
		_data = JSON.parse_string(FileAccess.get_file_as_string(DATA))
		for sound: String in _data["auras"]:
			for id in _data["auras"][sound]["spells"]:
				_auras[int(id)] = [sound, _data["auras"][sound]]
		for list in ["dots", "heals", "heal_ticks"]:
			_lists[list] = {}
			for id in _data[list]:
				_lists[list][int(id)] = true
	return _data


## Its own sounds {cast, go, hit, zone, zone_hit}; {} if it sounds like its school.
static func of(spell_id: int) -> Dictionary:
	return data()["spells"].get(str(spell_id), {})


## What its effect sounds like when it starts: [sound, {off, broken, on_others}]; ["", {}] if nothing special.
static func aura(spell_id: int) -> Array:
	data()
	return _auras.get(spell_id, ["", {}])


static func is_in(list: String, spell_id: int) -> bool:
	data()
	return _lists[list].has(spell_id)


## Something that comes by itself (the anger of a blow received, a second
## arrow): the server gives the casts of a player a number, and this has none.
static func is_by_itself(f: Dictionary, caster: EntityView) -> bool:
	return f["cast_id"] == 0 and caster != null and caster.fields["type"] == Opcodes.ObjectType.OBJECT_PLAYER and of(f["spell_id"]).is_empty()
