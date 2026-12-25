class_name ProfessionController
extends RefCounted
## Professions (13): what we know, gathering and crafting. The professions,
## ranks, recipes and who teaches them are game data (client/data/
## professions.json, generated); the server checks every request.

signal changed
## Gathering or crafting started or ended: {text, total_ms} or {}.
signal work_changed(work: Dictionary)
signal message(text: String, color_token: String)
signal crafted(item_id: int)
signal gathered(items: Array)

const DATA_PATH := "res://data/professions.json"
const GATHER_RANGE := 2.0  # tiles
static var _data := {}

var world: Transport
var vigor := 0
var max_vigor := 0
var known := {}  # profession_id -> {skill, max_skill, rank}
var recipes := {}  # recipe_id -> true
var working := {}  # {text_key, recipe_id, total_ms}
var _dispatcher := PacketDispatcher.new()


static func data() -> Dictionary:
	if _data.is_empty():
		_data = JSON.parse_string(FileAccess.get_file_as_string(DATA_PATH))
	return _data


## The entry of a list of the data ("professions", "recipes") by its id, or {}.
static func info(list: String, id_name: String, id: int) -> Dictionary:
	for entry in data()[list]:
		if int(entry[id_name]) == id:
			return entry
	return {}


static func profession(id: int) -> Dictionary:
	return info("professions", "profession_id", id)


static func recipe(id: int) -> Dictionary:
	return info("recipes", "recipe_id", id)


static func rank(number: int) -> Dictionary:
	return info("ranks", "rank", number)


## "profession.mining" -> the text PROFESSION_MINING.
static func text_of(entry: Dictionary) -> String:
	return TranslationServer.translate(String(entry.get("name_key", "")).to_upper().replace(".", "_"))


static func icon_of(entry: Dictionary) -> String:
	return "icon.profession@" + String(entry.get("name_key", "")).get_slice(".", 1)


## Recipes of a profession, from the easiest.
static func recipes_of(profession_id: int) -> Array:
	var list: Array = data()["recipes"].filter(func(r: Dictionary) -> bool: return int(r["profession_id"]) == profession_id)
	list.sort_custom(func(a: Dictionary, b: Dictionary) -> bool: return a["skill_required"] < b["skill_required"])
	return list


## What a creature teaches: [{profession_id, max_rank}].
static func taught_by(creature_entry: int) -> Array:
	return data()["trainers"].filter(func(t: Dictionary) -> bool: return int(t["creature_entry"]) == creature_entry)


## The colour of a recipe for our skill, as in WoW: orange (always improves),
## yellow, green and grey (nothing to learn).
static func recipe_token(entry: Dictionary, skill: int) -> String:
	if skill < int(entry["skill_required"]):
		return "difficulty_red"
	if skill < int(entry["skill_yellow"]):
		return "difficulty_orange"
	if skill < int(entry["skill_green"]):
		return "difficulty_yellow"
	return "difficulty_green" if skill < int(entry["skill_grey"]) else "difficulty_grey"


func _init(world_connection: Transport) -> void:
	world = world_connection
	_dispatcher.state = Opcodes.STATE_IN_WORLD
	_dispatcher.register(Opcodes.SMSG_PROFESSIONS, func(f: Dictionary) -> void:
		vigor = f["vigor"]
		max_vigor = f["max_vigor"]
		known.clear()
		recipes.clear()
		for p in f["professions"]:
			known[p["profession_id"]] = p
		for r in f["recipes"]:
			recipes[r["recipe_id"]] = true
		changed.emit())
	_dispatcher.register(Opcodes.SMSG_SKILL_UPDATE, _on_skill)
	_dispatcher.register(Opcodes.SMSG_LEARN_PROFESSION_RESULT, func(f: Dictionary) -> void:
		for r in f["recipes"]:
			recipes[r["recipe_id"]] = true
		if f["result"] != Opcodes.ProfessionResult.PROF_OK:
			_say(Opcodes.ProfessionResult.find_key(f["result"]), "error")
		changed.emit())
	_dispatcher.register(Opcodes.SMSG_LEARN_RECIPE_RESULT, func(f: Dictionary) -> void:
		if f["result"] == Opcodes.ProfessionResult.PROF_OK:
			recipes[f["recipe_id"]] = true
			_say("PROF_RECIPE_LEARNED", "gold")
		else:
			_say(Opcodes.ProfessionResult.find_key(f["result"]), "error")
		changed.emit())
	_dispatcher.register(Opcodes.SMSG_GATHER_START, func(f: Dictionary) -> void: _work("PROF_GATHERING", 0, f["cast_ms"]))
	_dispatcher.register(Opcodes.SMSG_GATHER_RESULT, func(f: Dictionary) -> void:
		_work("", 0, 0)
		if f["result"] == Opcodes.GatherResult.GATHER_OK:
			vigor = f["vigor"]
			gathered.emit(f["items"])
			changed.emit()
		else:
			_say(Opcodes.GatherResult.find_key(f["result"]), "error"))
	_dispatcher.register(Opcodes.SMSG_CRAFT_START, func(f: Dictionary) -> void: _work("PROF_CRAFTING", f["recipe_id"], f["cast_ms"]))
	_dispatcher.register(Opcodes.SMSG_CRAFT_RESULT, func(f: Dictionary) -> void:
		_work("", 0, 0)
		if f["result"] == Opcodes.CraftResult.CRAFT_OK:
			crafted.emit(f["item_id"])
		else:
			_say(Opcodes.CraftResult.find_key(f["result"]), "error")
		changed.emit())
	_dispatcher.listen(world)


## Leaving the world: stops listening to the server.
func close() -> void:
	_dispatcher.close()


func gather(node_guid: int) -> void:
	world.send_fields(Opcodes.CMSG_GATHER, {"node_guid": node_guid})


func craft(recipe_id: int, count: int) -> void:
	world.send_fields(Opcodes.CMSG_CRAFT, {"recipe_id": recipe_id, "count": clampi(count, 1, 20)})


func cancel_craft() -> void:
	world.send_fields(Opcodes.CMSG_CRAFT_CANCEL, {})


func learn(trainer_guid: int, profession_id: int) -> void:
	world.send_fields(Opcodes.CMSG_LEARN_PROFESSION, {"trainer_guid": trainer_guid, "profession_id": profession_id})


func learn_recipe(trainer_guid: int, recipe_id: int) -> void:
	world.send_fields(Opcodes.CMSG_LEARN_RECIPE, {"trainer_guid": trainer_guid, "recipe_id": recipe_id})


func unlearn(profession_id: int) -> void:
	world.send_fields(Opcodes.CMSG_UNLEARN_PROFESSION, {"profession_id": profession_id, "confirm": 1})


func skill_of(profession_id: int) -> int:
	return int(known.get(profession_id, {}).get("skill", 0))


func _on_skill(f: Dictionary) -> void:
	var id: int = f["profession_id"]
	var before: Dictionary = known.get(id, {})
	if f["rank"] == 0:
		known.erase(id)
		for r in recipes_of(id):
			recipes.erase(int(r["recipe_id"]))
	else:
		known[id] = f
		if before.is_empty() or before["rank"] != f["rank"]:
			_say("PROF_RANK_LEARNED", "gold", {"profession": text_of(profession(id)), "rank": text_of(rank(f["rank"]))})
		elif before["skill"] != f["skill"]:
			_say("PROF_SKILL_UP", "gold", {"profession": text_of(profession(id)), "skill": f["skill"]})
	changed.emit()


func _work(text_key: String, recipe_id: int, total_ms: int) -> void:
	working = {} if text_key == "" else {"text_key": text_key, "recipe_id": recipe_id, "total_ms": total_ms}
	work_changed.emit(working)


func _say(text_key: String, token: String, values: Dictionary = {}) -> void:
	message.emit(TranslationServer.translate(text_key).format(values), token)
