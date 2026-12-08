class_name Credits
extends RefCounted
## The credits file of the LPC character pieces (client/assets/characters/
## CREDITOS.md). Their licences (CC-BY, OGA-BY) require showing the authors in
## the game: the login screen has a Credits button.

const PATH := "res://assets/characters/CREDITOS.md"


## The credits as plain text (Markdown marks removed), or a note if missing.
static func read() -> String:
	if not FileAccess.file_exists(PATH):
		return TranslationServer.translate("CREDITS_MISSING")
	var text := FileAccess.get_file_as_string(PATH)
	for mark in ["**", "## ", "# "]:
		text = text.replace(mark, "")
	return text
