class_name Credits
extends RefCounted
## The credits file of the LPC character pieces (client/assets/characters/
## CREDITOS.md). Their licences (CC-BY, OGA-BY) require showing the authors in
## the game: the login screen has a Credits button.

const PATH := "res://assets/characters/CREDITOS.md"
## The authors' notes come in English: {"original note": "in Spanish"}.
const NOTES_PATH := "res://i18n/credits_notes.es.json"
const NOTE_MARK := "- Notas: "


## The credits as plain text (Markdown marks removed), or a note if missing.
static func read() -> String:
	if not FileAccess.file_exists(PATH):
		return TranslationServer.translate("CREDITS_MISSING")
	var notes: Dictionary = JSON.parse_string(FileAccess.get_file_as_string(NOTES_PATH))
	var link := RegEx.create_from_string("\\[([^\\]]*)\\]\\(([^)]*)\\)")  # [text](address)
	var lines := PackedStringArray()
	for line in FileAccess.get_file_as_string(PATH).split("\n"):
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
