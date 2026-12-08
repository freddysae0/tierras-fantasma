class_name LpcCharacter
extends Node2D
## A character built from LPC layers (body, head, hair, beard, clothes), all
## sheets in the universal LPC layout: 64 × 64 cells, 13 columns, rows per
## animation in the order back, left, front, right (guia-de-arte.md).
## Each layer can be recoloured with a palette ramp (palette_swap.gdshader).
##
## The layers come from client/assets/characters/manifest.json. Without it
## (the art is not exported yet), the provisional CharacterPreview is drawn.

const MANIFEST := "res://assets/characters/manifest.json"
const ART_DIR := "res://assets/characters"
const CELL := 64
const COLUMNS := 13
const ROWS := 21
## First row of each animation; + direction row (0 back, 1 left, 2 front, 3 right).
const ANIMATIONS := {"cast": [0, 7], "thrust": [4, 8], "walk": [8, 9], "slash": [12, 6], "shoot": [16, 13], "hurt": [20, 6]}
const WALK_FPS := 10.0
const SHADER := preload("res://characters/palette_swap.gdshader")

static var _manifest := {}
static var _manifest_loaded := false

var race_id := 1
var appearance := {}
## 0 down, 1 left, 2 right, 3 up (protocol order).
var facing := 0
var moving := false
var _layers: Array[Sprite2D] = []
var _fallback: CharacterPreview
var _time := 0.0


static func manifest() -> Dictionary:
	if not _manifest_loaded:
		_manifest_loaded = true
		if FileAccess.file_exists(MANIFEST):
			var parsed: Variant = JSON.parse_string(FileAccess.get_file_as_string(MANIFEST))
			if typeof(parsed) == TYPE_DICTIONARY:
				_manifest = parsed
	return _manifest


static func has_art() -> bool:
	return not manifest().is_empty()


func setup(race: int, look: Dictionary) -> void:
	race_id = race
	appearance = look.duplicate()
	for layer in _layers:
		layer.queue_free()
	_layers.clear()
	if _fallback != null:
		_fallback.queue_free()
		_fallback = null
	var pieces := layers_for(race, look)
	if pieces.is_empty():
		_fallback = CharacterPreview.new()
		_fallback.spin = false
		_fallback.pixel_scale = 1
		_fallback.setup(race, look)
		add_child(_fallback)
		return
	for piece in pieces:
		var sprite := Sprite2D.new()
		sprite.texture = load(ART_DIR.path_join(piece["file"]))
		sprite.hframes = COLUMNS
		sprite.vframes = ROWS
		sprite.centered = false
		sprite.position = Vector2(-CELL / 2.0, -CELL + 4)  # feet on the node's origin
		var recolour: Dictionary = piece.get("recolour", {})
		if not recolour.is_empty():
			sprite.material = recolour_material(recolour)
		add_child(sprite)
		_layers.append(sprite)
	_update_frame()


## The layers (file, z, ramp colours) for a race and appearance, sorted by z.
static func layers_for(race: int, look: Dictionary) -> Array:
	var m := manifest()
	if m.is_empty():
		return []
	var result := []
	for layer in m.get("layers", []):
		if int(layer["race_id"]) != race and int(layer["race_id"]) != 0:
			continue
		var slot: String = layer["slot"]
		if look.has(slot) and int(look[slot]) != int(layer.get("option", 0)):
			continue
		if slot == "beard" and int(look.get("beard", 0)) == 0:
			continue
		var entry: Dictionary = layer.duplicate()
		entry["recolour"] = _recolour_for(m, layer.get("palette", ""), race, look)
		result.append(entry)
	result.sort_custom(func(a: Dictionary, b: Dictionary) -> bool: return int(a.get("z", 0)) < int(b.get("z", 0)))
	return result


## How to recolour a layer:
## - "skin": exact swap, palettes.skin_swap = {"from": [6 colours], "<race_id>": [[6 colours per tone], …]}
##   (the table of art/palettes/char.json);
## - "hair": luminance ramp, palettes.hair = [[dark … light], …] indexed by hair_color.
## Returns {"swap_from", "swap_to"} or {"ramp"} or {}.
static func _recolour_for(m: Dictionary, palette: String, race: int, look: Dictionary) -> Dictionary:
	var palettes: Dictionary = m.get("palettes", {})
	match palette:
		"skin":
			var table: Dictionary = palettes.get("skin_swap", {})
			var tones: Array = table.get(str(race), [])
			if tones.is_empty():
				return {}  # this race keeps the LPC light skin
			return {"swap_from": table["from"], "swap_to": tones[int(look.get("skin_tone", 0)) % tones.size()]}
		"hair":
			var ramps: Array = palettes.get("hair", [])
			return {"ramp": ramps[int(look.get("hair_color", 0)) % ramps.size()]} if not ramps.is_empty() else {}
	return {}


static func recolour_material(recolour: Dictionary) -> ShaderMaterial:
	var material := ShaderMaterial.new()
	material.shader = SHADER
	if recolour.has("swap_from"):
		var from := PackedColorArray()
		var to := PackedColorArray()
		for i in mini(recolour["swap_from"].size(), 8):
			from.append(Color(recolour["swap_from"][i]))
			to.append(Color(recolour["swap_to"][i]))
		material.set_shader_parameter("mode", 1)
		material.set_shader_parameter("swap_from", from)
		material.set_shader_parameter("swap_to", to)
		material.set_shader_parameter("swap_count", from.size())
	elif recolour.has("ramp"):
		material.set_shader_parameter("mode", 2)
		material.set_shader_parameter("ramp", ramp_texture(recolour["ramp"]))
	return material


## A 1-pixel-high texture with the ramp colours, dark to light.
static func ramp_texture(colors: Array) -> ImageTexture:
	var image := Image.create(colors.size(), 1, false, Image.FORMAT_RGBA8)
	for i in colors.size():
		image.set_pixel(i, 0, Color(colors[i]))
	return ImageTexture.create_from_image(image)


## Row of the LPC sheet for an animation and a protocol facing.
static func sheet_row(animation: String, protocol_facing: int) -> int:
	var lpc_direction: int = {0: 2, 1: 1, 2: 3, 3: 0}[protocol_facing]  # protocol -> back/left/front/right
	return ANIMATIONS[animation][0] + lpc_direction


func _process(delta: float) -> void:
	_time += delta
	if _fallback != null:
		_fallback.facing = facing
		return
	_update_frame()


func _update_frame() -> void:
	var row := sheet_row("walk", facing)
	var column := 0
	if moving:
		column = 1 + int(_time * WALK_FPS) % (ANIMATIONS["walk"][1] - 1)  # frame 0 is standing
	for layer in _layers:
		layer.frame_coords = Vector2i(column, row)
