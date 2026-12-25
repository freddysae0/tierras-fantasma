class_name UnitVoice
extends RefCounted
## Who sounds like what: from the drawing of a creature, or the race of a
## player, to its voice (data/sounds.json, "voices").


## The art of a creature ("mob.wolf"), without its variant; "" for people.
static func art_of(fields: Dictionary, template: Dictionary) -> String:
	var key: String = template.get("sprite_key", "")
	if key.begins_with("npc/") or fields["type"] == Opcodes.ObjectType.OBJECT_PLAYER:
		return ""
	var art := CreaturePuppet.art_for(key) if key != "" else CreaturePuppet.initial_art(fields["template_id"])
	return art.get_slice("@", 0)


## [voice, pitch] of any unit; ["", 1.0] for what has none (plants, veins).
static func of(fields: Dictionary, template: Dictionary) -> Array:
	var rules := SoundBank.rules()
	if fields["type"] == Opcodes.ObjectType.OBJECT_GAMEOBJECT:
		return ["", 1.0]
	var art := art_of(fields, template)
	if art == "":
		var by_race: Array = rules["voice_by_race"].get(str(int(fields["race_id"])), ["human", 1.0])
		return [by_race[0], float(by_race[1]) * (float(rules["female_pitch"]) if fields["body_type"] == 1 else 1.0)]
	if rules["voices"].has(art):
		return [rules["voices"][art], 1.0]
	# A creature newer than the list: some word of its name will tell.
	for word: String in rules["voices_by_word"]:
		if art.contains(word):
			return [rules["voices_by_word"][word], 1.0]
	return [rules["voice_default"], 1.0]


static func has_steps(art: String) -> bool:
	return not SoundBank.rules()["silent_steps"].has(art)
