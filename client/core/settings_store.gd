class_name SettingsStore
extends RefCounted
## Player options saved in a ConfigFile (user://settings.cfg).
## Every option has a default in DEFAULTS: a missing or broken file never
## leaves the game without a value. Never stores passwords or tokens.

const DEFAULTS := {
	"account": {
		"remember": false,
		"name": "",  # only the account name, never the password (as in WoW)
	},
	"realm": {
		"last_id": 0,
		"last_character": "",
	},
	"video": {
		"fullscreen": false,
		"pixel_scale": 0,  # 0 = automatic (largest integer scale that fits)
	},
	"ui": {
		"scale": 1.0,
	},
	"audio": {
		"master": 1.0,
		"music": 0.8,
		"sfx": 1.0,
	},
}

var path: String
var _config := ConfigFile.new()


func _init(file_path: String = "user://settings.cfg") -> void:
	path = file_path


## Loads the file if it exists. A missing file is not an error.
func load_file() -> Error:
	_config = ConfigFile.new()
	if not FileAccess.file_exists(path):
		return OK
	var err := _config.load(path)
	if err != OK:
		_config = ConfigFile.new()  # broken file: back to defaults
	return err


func save_file() -> Error:
	return _config.save(path)


## Returns the saved value, or the default if it is missing or of the wrong type.
func get_value(section: String, key: String) -> Variant:
	assert(DEFAULTS.has(section) and DEFAULTS[section].has(key), "Unknown setting %s/%s" % [section, key])
	var fallback: Variant = DEFAULTS[section][key]
	var value: Variant = _config.get_value(section, key, fallback)
	if typeof(value) != typeof(fallback):
		return fallback
	return value


func set_value(section: String, key: String, value: Variant) -> void:
	assert(DEFAULTS.has(section) and DEFAULTS[section].has(key), "Unknown setting %s/%s" % [section, key])
	_config.set_value(section, key, value)
