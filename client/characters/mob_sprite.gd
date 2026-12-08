class_name MobSprite
extends Node2D
## A creature drawn from its exported sheet (client/assets/mobs/mob.<name>.png):
## 4 columns (frames) × 16 rows: walk, attack, hurt (2 frames), die, each in
## the order back, left, front, right. Without a sheet, the provisional figure.

const MOBS_DIR := "res://assets/mobs"
const COLUMNS := 4
const ROWS := 16
const WALK_FPS := 6.0
## Fallback creature template -> art, used by the simulated server; the real
## server says the art in SMSG_CREATURE_QUERY_RESPONSE (sprite_key).
const ART_BY_TEMPLATE := {1: "mob.boar", 2: "mob.wolf"}

var facing := 0  # protocol order: 0 down, 1 left, 2 right, 3 up
var moving := false
var _sprite: Sprite2D
var _fallback: CharacterPreview
var _time := 0.0
var _walk_time := 0.0


## [param sprite_key]: art id from the creature template ("mob.boar"); empty
## falls back to the template table.
func setup(template_id: int, sprite_key: String = "") -> void:
	for child in get_children():
		child.queue_free()
	_sprite = null
	_fallback = null
	var art: String = sprite_key if sprite_key != "" else ART_BY_TEMPLATE.get(template_id, "")
	var path := MOBS_DIR.path_join(art + ".png")
	if art != "" and ResourceLoader.exists(path):
		_sprite = Sprite2D.new()
		_sprite.texture = load(path)
		_sprite.hframes = COLUMNS
		_sprite.vframes = ROWS
		var cell := _sprite.texture.get_size() / Vector2(COLUMNS, ROWS)
		_sprite.centered = false
		_sprite.position = Vector2(-cell.x / 2, -cell.y + 4)
		add_child(_sprite)
	else:
		_fallback = CharacterPreview.new()
		_fallback.spin = false
		_fallback.pixel_scale = 1
		_fallback.setup(6, {})
		_fallback.modulate = Color(0.75, 0.55, 0.4)
		add_child(_fallback)


## Row for walking in a protocol facing (rows are back, left, front, right).
static func walk_row(protocol_facing: int) -> int:
	return {0: 2, 1: 1, 2: 3, 3: 0}[protocol_facing]


func _process(delta: float) -> void:
	_time += delta
	if _fallback != null:
		_fallback.facing = facing
		return
	_walk_time = _walk_time + delta if moving else 0.0
	var column := int(_walk_time * WALK_FPS) % COLUMNS if moving else 0
	_sprite.frame_coords = Vector2i(column, walk_row(facing))
