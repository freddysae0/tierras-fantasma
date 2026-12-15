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
const SHADER := preload("res://characters/palette_swap.gdshader")

static var _manifest := {}
static var _manifest_loaded := false

var race_id := 1
var appearance := {}
## 0 down, 1 left, 2 right, 3 up (protocol order).
var facing := 0
var moving := false
## Turn slowly through the four directions (character screens).
var spin := false
## Pixels walked since it started: they, not the time, move the legs (WalkCycle).
var walked := 0.0
## Blows, spells, hits and death, over the walk.
var action := LpcAction.new()
const SPIN_ORDER := [0, 1, 3, 2]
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


## The sheets setup() will use, without repeating any.
static func texture_paths(race: int, look: Dictionary) -> Array:
	var paths := {}
	for piece in layers_for(race, look):
		paths[ART_DIR.path_join(piece["file"])] = true
	return paths.keys()


## Appearance slots chosen in character creation; one layer each.
const APPEARANCE_LAYERS: Array[String] = ["body_type", "head", "hair_style", "beard"]
## Clothes (torso, legs, feet): option from the look if it has one (NPC
## outfits), otherwise 0 until visible equipment (10) drives them.
const OUTFIT_LAYERS: Array[String] = ["torso", "legs", "feet"]


## The layers (file, z, recolour) for a race and appearance, sorted by z.
## Rules (client/assets/characters/manifest.json):
## - a layer belongs to the race (race_id) or to any (0), and to the body type
##   (body_type) or to any (-1);
## - appearance slots draw the chosen option; if the race has no layer for it,
##   option 0 (beard 0 = no beard);
## - race_feature layers (elf ears, gnome nose, troll tusks) are always drawn;
## - clothes (torso, legs, feet) use option 0 until the equipment decides.
static func layers_for(race: int, look: Dictionary) -> Array:
	var m := manifest()
	if m.is_empty():
		return []
	var body := int(look.get("body_type", 0))
	var candidates: Array = m.get("layers", []).filter(func(l: Dictionary) -> bool:
		return (int(l["race_id"]) == race or int(l["race_id"]) == 0) and (int(l.get("body_type", -1)) in [-1, body]))
	var result := []
	for slot in APPEARANCE_LAYERS + OUTFIT_LAYERS + ["race_feature"]:
		var of_slot: Array = candidates.filter(func(l: Dictionary) -> bool: return l["slot"] == slot)
		if of_slot.is_empty():
			continue
		var chosen: Array
		if slot == "race_feature":
			chosen = of_slot
		else:
			# Clothes: the outfit in the look (NPCs by trade) or option 0.
			var wanted := int(look.get(slot, 0))
			if slot == "body_type":
				wanted = body
			if slot == "beard" and wanted == 0:
				continue
			chosen = of_slot.filter(func(l: Dictionary) -> bool: return int(l["option"]) == wanted)
			if chosen.is_empty():
				chosen = of_slot.filter(func(l: Dictionary) -> bool: return int(l["option"]) == of_slot[0]["option"])
		for layer in chosen:
			var entry: Dictionary = layer.duplicate()
			entry["recolour"] = _recolour_for(m, layer.get("palette", ""), race, look)
			result.append(entry)
	result.sort_custom(func(a: Dictionary, b: Dictionary) -> bool: return int(a.get("z", 0)) < int(b.get("z", 0)))
	return result


## How to recolour a layer, always colour by colour (no banding):
## - "skin": palettes.skin_swap.from -> palettes.skin_swap[race][skin_tone]
##   (a race without tones keeps its sheet as it is);
## - "hair": palettes.hair_from -> palettes.hair[hair_color].
## Returns {"swap_from", "swap_to"}, or {"ramp"} for an old-style ramp, or {}.
static func _recolour_for(m: Dictionary, palette: String, race: int, look: Dictionary) -> Dictionary:
	var palettes: Dictionary = m.get("palettes", {})
	match palette:
		"skin":
			var table: Dictionary = palettes.get("skin_swap", {})
			var tones: Array = table.get(str(race), [])
			if tones.is_empty():
				return {}
			return {"swap_from": table["from"], "swap_to": tones[int(look.get("skin_tone", 0)) % tones.size()]}
		"hair":
			var colours: Array = palettes.get("hair", [])
			if colours.is_empty():
				return {}
			var chosen: Array = colours[int(look.get("hair_color", 0)) % colours.size()]
			if palettes.has("hair_from"):
				return {"swap_from": palettes["hair_from"], "swap_to": chosen}
			return {"ramp": chosen}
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
	if not moving:
		walked = 0.0
	action.advance(delta)
	if spin:
		facing = SPIN_ORDER[int(_time / 1.5) % SPIN_ORDER.size()]
	if _fallback != null:
		_fallback.facing = facing
		return
	_update_frame()


func _update_frame() -> void:
	var cell := action.cell(facing, moving)
	if cell.x < 0:
		cell = Vector2i(0, sheet_row("walk", facing))
		if moving:
			# The cycle only advances while walking, and starts on the first step.
			cell.x = 1 + WalkCycle.frame(walked, WalkCycle.character_pixels(), ANIMATIONS["walk"][1] - 1)  # frame 0 is standing
	var tint := action.tint()
	for layer in _layers:
		layer.frame_coords = cell
		layer.self_modulate = tint
