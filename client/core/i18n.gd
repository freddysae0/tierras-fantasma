class_name I18n
extends RefCounted
## Player-facing texts live in i18n/<locale>.json ({"KEY": "Texto"}), never in
## the code. Code and scenes only use keys; Godot translates them with tr()
## and the automatic translation of Control nodes.

const DIRECTORY := "res://i18n"


## Loads i18n/<locale>.json into a Translation. Returns null if it fails.
static func load_translation(locale: String, directory: String = DIRECTORY) -> Translation:
	var path := directory.path_join(locale + ".json")
	var text := FileAccess.get_file_as_string(path)
	if text.is_empty():
		return null
	var data: Variant = JSON.parse_string(text)
	if typeof(data) != TYPE_DICTIONARY:
		return null
	var translation := Translation.new()
	translation.locale = locale
	for key in data:
		translation.add_message(StringName(key), StringName(str(data[key])))
	return translation


## Registers the translation and makes it the active locale.
static func install(locale: String) -> bool:
	var translation := load_translation(locale)
	if translation == null:
		return false
	TranslationServer.add_translation(translation)
	TranslationServer.set_locale(locale)
	return true
