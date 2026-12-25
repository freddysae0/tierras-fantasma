class_name AchievementController
extends RefCounted
## Achievements (20): the ones we have, the progress of the rest and the news
## of ours and of who is around. Names and criteria are game data
## (client/data/achievements.json, generated).

signal changed
signal earned(character_name: String, achievement: Dictionary, ours: bool)

const DATA_PATH := "res://data/achievements.json"
static var _data := {}

var my_guid := 0
var points := 0
var done := {}  # achievement_id -> unix time
var counters := {}  # criteria_id -> counter
var _dispatcher := PacketDispatcher.new()


static func data() -> Dictionary:
	if _data.is_empty():
		_data = JSON.parse_string(FileAccess.get_file_as_string(DATA_PATH))
	return _data


static func achievement(id: int) -> Dictionary:
	for a in data()["achievements"]:
		if int(a["id"]) == id:
			return a
	return {}


func _init(world: Transport, own_guid: int) -> void:
	my_guid = own_guid
	_dispatcher.state = Opcodes.STATE_IN_WORLD
	_dispatcher.register(Opcodes.SMSG_ALL_ACHIEVEMENTS, func(f: Dictionary) -> void:
		if f["character_guid"] != my_guid:
			return
		points = f["total_points"]
		for a in f["achievements"]:
			done[a["achievement_id"]] = a["earned_at"]
		changed.emit())
	_dispatcher.register(Opcodes.SMSG_CRITERIA_UPDATE, func(f: Dictionary) -> void:
		for c in f["criteria"]:
			counters[c["criteria_id"]] = c["counter"]
		changed.emit())
	_dispatcher.register(Opcodes.SMSG_ACHIEVEMENT_EARNED, func(f: Dictionary) -> void:
		var ours: bool = f["character_guid"] == my_guid
		var what := achievement(f["achievement_id"])
		if ours and not done.has(f["achievement_id"]):
			done[f["achievement_id"]] = f["earned_at"]
			points += int(what.get("points", 0))
			changed.emit()
		if not what.is_empty():
			earned.emit(f["name"], what, ours))
	_dispatcher.listen(world)


## Leaving the world: stops listening to the server.
func close() -> void:
	_dispatcher.close()


## [{text, current, needed, done}] of an achievement.
func criteria_of(what: Dictionary) -> Array[Dictionary]:
	var list: Array[Dictionary] = []
	for c in what["criteria"]:
		var needed := int(c["count"])
		var current := mini(int(counters.get(int(c["id"]), 0)), needed)
		if done.has(int(what["id"])):
			current = needed
		list.append({"text": c["description"], "current": current, "needed": needed, "done": current >= needed})
	return list
