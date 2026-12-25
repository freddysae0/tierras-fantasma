class_name SoundBank
extends RefCounted
## The sounds of the game: which files there are (assets/audio/manifest.json,
## made by tools/audio/build.py) and how each one is played (data/sounds.json).
## Sounds are called by their name in tools/audio: "quest_done" is any of its
## takes, "quest_done_1", "quest_done_2"…

const DIR := "res://assets/audio"
const MANIFEST := DIR + "/manifest.json"
const RULES := "res://data/sounds.json"

static var _files := {}  # "sfx/step_grass_1" -> {file, kind, seconds}
static var _rules := {}
static var _takes := {}  # name -> its ids
static var _definitions := {}
static var _streams := {}  # id -> AudioStream
static var _asked := {}  # id -> true: being read in another thread
static var missing := {}  # what was asked for and does not exist


static func files() -> Dictionary:
	if _files.is_empty() and FileAccess.file_exists(MANIFEST):
		_files = JSON.parse_string(FileAccess.get_file_as_string(MANIFEST))["sounds"]
	return _files


static func rules() -> Dictionary:
	if _rules.is_empty():
		_rules = JSON.parse_string(FileAccess.get_file_as_string(RULES))
	return _rules


static func seconds(id: String) -> float:
	return files().get(id, {}).get("seconds", 0.0)


## Whether there is such an effect, for what may well not exist (the shout of
## a creature that has none): asking does not count as missing.
static func has(sound: String) -> bool:
	return files().has("sfx/%s_1" % sound)


## The takes of an effect, as ids of files(); empty if there is no such sound.
static func takes(sound: String) -> Array:
	if not _takes.has(sound):
		var ids := []
		while files().has("sfx/%s_%d" % [sound, ids.size() + 1]):
			ids.append("sfx/%s_%d" % [sound, ids.size() + 1])
		_takes[sound] = ids
		if ids.is_empty():
			missing[sound] = true
	return _takes[sound]


## How an effect is played: the default, and over it every rule its name
## starts with, from the shortest to the longest.
static func definition(sound: String) -> Dictionary:
	if not _definitions.has(sound):
		var found: Dictionary = rules()["default"].duplicate()
		var names: Array = rules()["sounds"].keys().filter(func(n: String) -> bool: return sound.begins_with(n))
		names.sort_custom(func(a: String, b: String) -> bool: return a.length() < b.length())
		for n in names:
			found.merge(rules()["sounds"][n], true)
		_definitions[sound] = found
	return _definitions[sound]


## The sound of a file. The first time it is read in another thread, and until
## it arrives this returns null: nobody notices a step that is not heard, but
## a frame that stops, yes. With [param at_once], it waits.
static func stream(id: String, at_once: bool = false) -> AudioStream:
	if _streams.has(id):
		return _streams[id]
	if not files().has(id):
		missing[id] = true
		return null
	var path := DIR.path_join(files()[id]["file"])
	if not _asked.has(id) and not at_once:
		if ResourceLoader.load_threaded_request(path) == OK:
			_asked[id] = true
			return null
	var loaded: AudioStream = null
	if _asked.has(id):
		if not at_once and ResourceLoader.load_threaded_get_status(path) == ResourceLoader.THREAD_LOAD_IN_PROGRESS:
			return null
		loaded = ResourceLoader.load_threaded_get(path)
		_asked.erase(id)
	else:
		loaded = load(path)
	if loaded == null:
		missing[id] = true
		return null
	_set_loop(loaded, files()[id]["kind"] != "sfx")
	_streams[id] = loaded
	return loaded


## Music and backgrounds start again by themselves: here and not in the import
## of each file, so a new one cannot be forgotten.
static func _set_loop(s: AudioStream, on: bool) -> void:
	if s is AudioStreamOggVorbis:
		(s as AudioStreamOggVorbis).loop = on
	elif s is AudioStreamWAV and on:
		var wav := s as AudioStreamWAV
		wav.loop_mode = AudioStreamWAV.LOOP_FORWARD
		wav.loop_end = int(wav.get_length() * wav.mix_rate)


## Starts reading all the effects, which are small, before they are needed.
static func preload_effects() -> void:
	for id: String in files():
		if files()[id]["kind"] == "sfx":
			stream(id)


## Whether everything asked for has arrived.
static func is_idle() -> bool:
	for id: String in _asked.keys():
		if stream(id) == null and _asked.has(id):
			return false
	return true


## Waits for the threads and lets go of the sounds (when the game closes).
static func finish() -> void:
	for id: String in _asked.keys():
		ResourceLoader.load_threaded_get(DIR.path_join(files()[id]["file"]))
	_asked.clear()
	_streams.clear()
