extends RefCounted
## Character name rules of 02-personajes.md (R8-R12), only so the simulated
## server answers like the real one. The real check lives in server/.

const MIN_LENGTH := 2
const MAX_LENGTH := 12
const LETTERS := "abcdefghijklmnopqrstuvwxyzñçáéíóúàèìòùüï"
const KEY_MAP := {"ñ": "n", "ç": "c", "á": "a", "é": "e", "í": "i", "ó": "o", "ú": "u",
	"à": "a", "è": "e", "ì": "i", "ò": "o", "ù": "u", "ü": "u", "ï": "i"}
const RESERVED := ["gm", "admin", "moderador", "brumaria", "sello", "velo"]
const FILTER_WORDS := ["mierda", "puta", "joder"]


## Returns a CharCreateResult: CHAR_CREATE_SUCCESS or the first rule broken.
static func check(name: String) -> int:
	var lower := name.to_lower()
	if lower.length() < MIN_LENGTH or lower.length() > MAX_LENGTH:
		return Opcodes.CharCreateResult.CHAR_NAME_INVALID_LENGTH
	for c in lower:
		if not LETTERS.contains(c):
			return Opcodes.CharCreateResult.CHAR_NAME_INVALID_CHARACTERS
	for i in range(2, lower.length()):
		if lower[i] == lower[i - 1] and lower[i] == lower[i - 2]:
			return Opcodes.CharCreateResult.CHAR_NAME_THREE_CONSECUTIVE
	var name_key := key(name)
	if RESERVED.has(name_key):
		return Opcodes.CharCreateResult.CHAR_NAME_RESERVED
	for word in FILTER_WORDS:
		if name_key.contains(word):
			return Opcodes.CharCreateResult.CHAR_NAME_PROFANE
	return Opcodes.CharCreateResult.CHAR_CREATE_SUCCESS


## "pEÑA" -> "Peña" (R9).
static func normalize(name: String) -> String:
	var lower := name.to_lower()
	return lower.left(1).to_upper() + lower.substr(1)


## Comparison key (R11): lower case, no accents, ñ -> n, ç -> c.
static func key(name: String) -> String:
	var result := ""
	for c in name.to_lower():
		result += KEY_MAP.get(c, c)
	return result
