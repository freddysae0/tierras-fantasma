class_name UnitVoice
extends RefCounted
## Who sounds like what: from the drawing of a creature, or the race and the sex
## of a person, to its voice (data/sounds.json, "voices").


## The art of a creature ("mob.wolf"), without its variant; "" for people.
static func art_of(fields: Dictionary, template: Dictionary) -> String:
	return art_with_variant(fields, template).get_slice("@", 0)


static func art_with_variant(fields: Dictionary, template: Dictionary) -> String:
	var key: String = template.get("sprite_key", "")
	if key.begins_with("npc/") or fields["type"] == Opcodes.ObjectType.OBJECT_PLAYER:
		return ""
	return CreaturePuppet.art_for(key) if key != "" else CreaturePuppet.initial_art(fields["template_id"])


## The voice of any unit; "" for what has none (plants, veins).
static func of(fields: Dictionary, template: Dictionary) -> String:
	var rules := SoundBank.rules()
	if fields["type"] == Opcodes.ObjectType.OBJECT_GAMEOBJECT:
		return ""
	var art := art_of(fields, template)
	if art == "":
		var races: Dictionary = rules["voice_by_race"]
		return races.get(str(int(fields["race_id"])), races["1"]) + ("_f" if fields["body_type"] == 1 else "_m")
	var family: String = template.get("family", "")  # several families share a drawing
	if rules["voices_by_family"].has(family):
		return rules["voices_by_family"][family]
	if rules["voices"].has(art):
		return rules["voices"][art]
	# A creature newer than the list: some word of its name will tell.
	for word: String in rules["voices_by_word"]:
		if art.contains(word):
			return rules["voices_by_word"][word]
	return rules["voice_default"]


## The sound of what a unit says (alert, attack, hurt or death); "" if it says
## nothing. The voices of the races do not warn: an enemy with the looks of a
## person does it like any bandit.
static func line(fields: Dictionary, template: Dictionary, what: String) -> String:
	var voice := of(fields, template)
	for name: String in [voice, SoundBank.rules()["voice_default"]]:
		if name != "" and SoundBank.has("%s_%s" % [name, what]):
			return "%s_%s" % [name, what]
		if fields["type"] not in [Opcodes.ObjectType.OBJECT_CREATURE, Opcodes.ObjectType.OBJECT_NPC]:
			break
	return ""


static func has_steps(art: String) -> bool:
	return not SoundBank.rules()["silent_steps"].has(art)
