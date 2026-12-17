extends RefCounted
## How the clients of a multiplayer game (GroupPlayer) wait for each other:
## a shared folder with one file per step and role, <step>.<role>.json, that
## also carries what the others need to know. tools/multijugador.py uses the
## same files. Never exported.

## Posted by who leaves, or by the tool if its process ends: nobody waits for
## them any more.
const GONE := "gone"

var directory := ""
var role := ""


func _init(shared_directory: String, own_role: String) -> void:
	directory = shared_directory
	role = own_role
	DirAccess.make_dir_recursive_absolute(directory)


## We have reached [param step]. Written apart and renamed: nobody reads half
## of it.
func post(step: String, data: Dictionary = {}) -> void:
	var path := _path(step, role)
	var ready_data := data.duplicate()
	if data.has("guid"):
		ready_data["guid"] = str(data["guid"])  # 64 bits do not fit in a number of JSON
	var file := FileAccess.open(path + ".tmp", FileAccess.WRITE)
	if file == null:
		Log.error("play.sync_failed", {"step": step, "error": FileAccess.get_open_error()})
		return
	file.store_string(JSON.stringify(ready_data))
	file.close()
	DirAccess.rename_absolute(path + ".tmp", path)


## What [param who] posted, or empty if it has not yet.
func read(step: String, who: String) -> Dictionary:
	var data: Variant = _parse(step, who)
	return data if data != null else {}


## null if it is not there, or not readable yet: an instant after it appears,
## Windows can still keep it closed to others.
func _parse(step: String, who: String) -> Variant:
	var path := _path(step, who)
	if not FileAccess.file_exists(path):
		return null
	var json := JSON.new()
	if json.parse(FileAccess.get_file_as_string(path)) != OK or not json.data is Dictionary:
		return null
	return json.data


## Who of [param roles] has not arrived yet, without those who have gone.
func missing(step: String, roles: Array) -> Array:
	return roles.filter(func(who: String) -> bool: return _parse(step, who) == null and not is_gone(who))


func is_gone(who: String) -> bool:
	return FileAccess.file_exists(_path(GONE, who))


static func guid_of(data: Dictionary) -> int:
	return String(data.get("guid", "0")).to_int()


func _path(step: String, who: String) -> String:
	return directory.path_join("%s.%s.json" % [step, who])
