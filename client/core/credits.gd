class_name Credits
extends RefCounted
## The credits files of the LPC character pieces and of the fonts
## (CREDITOS.md). Their licences (CC-BY, OGA-BY, OFL) require showing the authors in
## the game: the login screen has a Credits button.

const PATHS: Array[String] = ["res://assets/characters/CREDITOS.md", "res://assets/font/CREDITOS.md"]
## The authors' notes come in English: {"original note": "in Spanish"}.
const NOTES_PATH := "res://i18n/credits_notes.es.json"
const NOTE_MARK := "- Notas: "


## The credits as plain text (Markdown marks removed), or a note if missing.
static func read() -> String:
	var texts := PackedStringArray()
	for path in PATHS:
		if not FileAccess.file_exists(path):
			return TranslationServer.translate("CREDITS_MISSING")
		texts.append(FileAccess.get_file_as_string(path))
	var notes: Dictionary = JSON.parse_string(FileAccess.get_file_as_string(NOTES_PATH))
	var link := RegEx.create_from_string("\\[([^\\]]*)\\]\\(([^)]*)\\)")  # [text](address)
	var lines := PackedStringArray()
	for line in "\n".join(texts).split("\n"):
		if line.begins_with(NOTE_MARK):
			var note := line.trim_prefix(NOTE_MARK).strip_edges()
			line = NOTE_MARK + notes.get(note, note)
		line = link.sub(line, "$1 ($2)", true)
		for mark in ["**", "`"]:
			line = line.replace(mark, "")
		for mark in ["## ", "# ", "- "]:
			line = line.trim_prefix(mark)
		lines.append(line)
	return "\n".join(lines)
