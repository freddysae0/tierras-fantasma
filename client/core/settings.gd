extends Node
## Autoload "Settings": the player's options (see SettingsStore).
##   Settings.get_value("audio", "music")

var store := SettingsStore.new("user://settings.cfg")


func _enter_tree() -> void:
	var err := store.load_file()
	if err != OK:
		Log.warn("settings.load_failed", {"error": err})


func get_value(section: String, key: String) -> Variant:
	return store.get_value(section, key)


func set_value(section: String, key: String, value: Variant) -> void:
	store.set_value(section, key, value)


func save() -> void:
	var err := store.save_file()
	if err != OK:
		Log.warn("settings.save_failed", {"error": err})
