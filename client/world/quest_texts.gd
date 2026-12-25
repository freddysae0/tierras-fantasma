class_name QuestTexts
extends RefCounted
## What the client remembers of the quests it has seen: title and objectives.
## The server only sends the texts with the details of a quest, and the log at
## login has just titles and numbers, so they are kept on disk for next time.

const MAX_QUESTS := 400

## Empty: only in memory (simulated server, tests).
var path := ""
var _quests := {}  # quest_id as text -> {title, objectives: [{text, count, type}]}


func _init(file_path: String = "") -> void:
	path = file_path
	if path != "" and FileAccess.file_exists(path):
		var saved: Variant = JSON.parse_string(FileAccess.get_file_as_string(path))
		if saved is Dictionary:
			_quests = saved


func title(quest_id: int) -> String:
	return _entry(quest_id).get("title", "")


## [{text, count, type}], empty if its details were never seen.
func objectives(quest_id: int) -> Array:
	return _entry(quest_id).get("objectives", [])


func learn(quest_id: int, quest_title: String, quest_objectives: Array = []) -> void:
	var entry := _entry(quest_id).duplicate()
	entry["title"] = quest_title
	if not quest_objectives.is_empty():
		entry["objectives"] = quest_objectives.map(func(o: Dictionary) -> Dictionary:
			return {"text": o["text"], "count": o["count"], "type": o["type"]})
	if entry == _entry(quest_id):
		return
	_quests.erase(str(quest_id))  # the newest at the end
	_quests[str(quest_id)] = entry
	while _quests.size() > MAX_QUESTS:
		_quests.erase(_quests.keys()[0])
	if path != "" and entry.has("objectives"):
		_save()


func _entry(quest_id: int) -> Dictionary:
	var entry: Variant = _quests.get(str(quest_id), {})
	return entry if entry is Dictionary else {}


func _save() -> void:
	DirAccess.make_dir_recursive_absolute(path.get_base_dir())
	var file := FileAccess.open(path, FileAccess.WRITE)
	if file != null:
		file.store_string(JSON.stringify(_quests))
