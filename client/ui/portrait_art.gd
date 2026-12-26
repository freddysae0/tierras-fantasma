class_name PortraitArt
extends RefCounted
## The portraits of the characters (data/portraits.json, drawn by
## tools/art/gen_portraits.py): puts together the layers of a race with the
## look that was chosen and the colours of its skin and its hair.

const PATH := "res://data/portraits.json"
const FACE_AT := 0.45  # of the height of the drawing: the middle of the face
const FIGURE_DETAIL := 2.0  # the interface is drawn for half of a 1080p screen
const KEEP := 40  # pictures kept: a list of characters and some looks

static var _data := {}
static var _pictures := {}  # key -> Texture2D, the oldest first


static func data() -> Dictionary:
	if _data.is_empty():
		_data = JSON.parse_string(FileAccess.get_file_as_string(PATH))
	return _data


## How a race is shown where nobody has chosen its look.
static func signature(race: int) -> Dictionary:
	return _race(race)["signature"]


## The two colours behind it: the middle and the edges.
static func backdrop(race: int) -> Array:
	return _race(race)["back"].map(func(code: String) -> Color: return Color(code))


## [param look]: the fields of the character (skin_tone, hair_style…).
## [param height]: in pixels of the screen. [param asleep]: with its eyes shut.
static func picture(race: int, look: Dictionary, height: int, asleep := false) -> Texture2D:
	var fields := GameData.APPEARANCE_SLOTS.map(func(slot: String) -> int: return int(look.get(slot, 0)))
	var key := [race, fields, height, asleep]
	if not _pictures.has(key):
		var image := Image.new()
		var error := image.load_svg_from_string(drawing(race, look, asleep), height / float(data()["size"][1]))
		if error != OK:
			Log.warn("client.portrait_failed", {"race": race, "error": error})
			return null
		if _pictures.size() >= KEEP:
			_pictures.erase(_pictures.keys()[0])
		_pictures[key] = ImageTexture.create_from_image(image)
	return _pictures[key]


## The person without a frame, for a round picture or a crowd: the middle of its
## face is the origin and it is [param tall] pixels from top to bottom.
static func figure(race: int, look: Dictionary, tall: float, asleep := false) -> Sprite2D:
	var sprite := Sprite2D.new()
	sprite.texture = picture(race, look, roundi(tall * FIGURE_DETAIL), asleep)
	sprite.texture_filter = CanvasItem.TEXTURE_FILTER_LINEAR
	sprite.scale = Vector2.ONE / FIGURE_DETAIL
	sprite.offset = Vector2(0, 0.5 - FACE_AT) * roundi(tall * FIGURE_DETAIL)
	return sprite


## The drawing as SVG, without its background.
static func drawing(race: int, look: Dictionary, asleep := false) -> String:
	var parts := PackedStringArray()
	for layer: Variant in _race(race)["layers"]:
		if layer is String:
			parts.append(layer)
		else:
			var options: Array = layer["options"]
			parts.append(options[(1 if asleep else 0) if layer["slot"] == "eyes" else int(look.get(layer["slot"], 0)) % options.size()])
	var skins: Array = _race(race)["skin"]
	var hairs: Array = data()["hair"]
	var skin: Array = skins[int(look.get("skin_tone", 0)) % skins.size()]
	var hair: Array = hairs[int(look.get("hair_color", 0)) % hairs.size()]
	var colours := {"skin": skin[0], "skin_shade": skin[1], "skin_light": skin[2], "hair": hair[0], "hair_light": hair[1], "hair_dark": hair[2]}
	var size: Array = data()["size"]
	return "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"%d\" height=\"%d\" viewBox=\"0 0 %d %d\">%s</svg>" % [
		size[0], size[1], size[0], size[1], "".join(parts).format(colours)]


static func _race(race: int) -> Dictionary:
	return data()["races"].get(str(race), data()["races"]["1"])
