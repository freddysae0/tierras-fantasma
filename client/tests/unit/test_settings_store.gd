extends GutTest
## S3: player options with defaults.

const PATH := "user://test_settings.cfg"


func before_each() -> void:
	DirAccess.remove_absolute(PATH)


func after_all() -> void:
	DirAccess.remove_absolute(PATH)


func test_missing_file_gives_defaults() -> void:
	var store := SettingsStore.new(PATH)
	assert_eq(store.load_file(), OK)
	assert_eq(store.get_value("audio", "music"), 0.8)
	assert_eq(store.get_value("account", "remember"), false)
	assert_eq(store.get_value("video", "pixel_scale"), 0)


func test_saved_values_survive_a_reload() -> void:
	var store := SettingsStore.new(PATH)
	store.set_value("account", "name", "freddy")
	store.set_value("audio", "music", 0.25)
	assert_eq(store.save_file(), OK)
	var again := SettingsStore.new(PATH)
	again.load_file()
	assert_eq(again.get_value("account", "name"), "freddy")
	assert_eq(again.get_value("audio", "music"), 0.25)


func test_wrong_type_falls_back_to_default() -> void:
	var file := FileAccess.open(PATH, FileAccess.WRITE)
	file.store_string('[audio]\nmusic="alto"\n')
	file.close()
	var store := SettingsStore.new(PATH)
	store.load_file()
	assert_eq(store.get_value("audio", "music"), 0.8)


func test_broken_file_falls_back_to_defaults() -> void:
	var file := FileAccess.open(PATH, FileAccess.WRITE)
	file.store_string("[[[ esto no es un ConfigFile")
	file.close()
	var store := SettingsStore.new(PATH)
	assert_ne(store.load_file(), OK)
	assert_engine_error("ConfigFile parse error", "Godot reports the broken file")
	assert_eq(store.get_value("ui", "scale"), 1.0)


func test_defaults_never_hold_secrets() -> void:
	for section in SettingsStore.DEFAULTS:
		for key in SettingsStore.DEFAULTS[section]:
			assert_false(JsonLogger.is_sensitive(key), "%s/%s looks like a secret" % [section, key])
