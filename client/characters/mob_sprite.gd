class_name MobSprite
extends Node2D
## A creature drawn from its exported sheet (client/assets/mobs/mob.<name>.png):
## 4 columns (frames) × 16 rows: walk, attack, hurt (2 frames), die, each in
## the order back, left, front, right. Without a sheet, the provisional figure.

const MOBS_DIR := "res://assets/mobs"
const COLUMNS := 4
const ROWS := 16
## Blows, hits and death; the walk goes by the pixels walked (WalkCycle).
const ACTION_FPS := 6.0
## The mock uses different IDs. A server reply always overrides the local index.
const MOCK_ART := {1: "mob.boar", 2: "mob.wolf"}
static var _initial_art := {}


var facing := 0  # protocol order: 0 down, 1 left, 2 right, 3 up
var moving := false
var _sprite: Sprite2D
var _fallback: CharacterPreview
enum Action { WALK, ATTACK, HURT, DEATH }
var _action := Action.WALK
var _action_time := 0.0
## Pixels walked since it started.
var walked := 0.0
var _cycle_pixels := 1.0
## Width and height of its drawing; zero without art.
var body_size := Vector2.ZERO
var _is_person := false


static func initial_art(template_id: int) -> String:
	if Game.args.use_mock:
		return MOCK_ART.get(template_id, "")
	if _initial_art.is_empty():
		var path := "res://assets/creature_art.json"
		if FileAccess.file_exists(path):
			_initial_art = JSON.parse_string(FileAccess.get_file_as_string(path))
	return _initial_art.get(str(template_id), "")


## [param sprite_key]: art id from the creature template ("mob.boar"); empty
## falls back to the template table.
func setup(template_id: int, sprite_key: String = "") -> void:
	for child in get_children():
		child.hide()
		child.queue_free()
	_sprite = null
	_fallback = null
	body_size = Vector2.ZERO
	_is_person = false
	var art: String = art_for(sprite_key) if sprite_key != "" else initial_art(template_id)
	var path := MOBS_DIR.path_join(art + ".png")
	if art != "" and ResourceLoader.exists(path):
		_sprite = Sprite2D.new()
		_sprite.texture = load(path)
		_sprite.hframes = COLUMNS
		_sprite.vframes = ROWS
		var cell := _sprite.texture.get_size() / Vector2(COLUMNS, ROWS)
		_sprite.centered = false
		_sprite.position = Vector2(-cell.x / 2, -cell.y + 4)
		_cycle_pixels = WalkCycle.pixels_for(art, int(cell.x))
		body_size = BodySize.of_mob(art, int(cell.x))
		_is_person = BodySize.is_person(art)
		add_child(_sprite)
	else:
		_fallback = CharacterPreview.new()
		_fallback.spin = false
		_fallback.pixel_scale = 1
		_fallback.setup(6, {})
		_fallback.modulate = Color(0.75, 0.55, 0.4)
		add_child(_fallback)


## The server's sprite_key ("creature/boar") -> the art catalogue's id
## ("mob.boar"). Names that differ between the two go in ALIASES; the
## sessions of the server and the art are agreeing on a single name.
const ALIASES := {"wolf_grey": "wolf", "bandit": "highwayman", "rat": "plague_rat", "raven": "crow",
	"drowned": "draugr", "plague_revenant": "wraith", "stone_giant": "giant", "cuelebre": "lindworm",
	"santa_compana": "wraith", "breach_goblin": "kobold", "breach_goblin_chief": "kobold"}


## The texture setup() will use, or "" if it would be the provisional figure.
static func texture_path(template_id: int, sprite_key: String) -> String:
	var art: String = art_for(sprite_key) if sprite_key != "" else initial_art(template_id)
	var path := MOBS_DIR.path_join(art + ".png")
	return path if art != "" and ResourceLoader.exists(path) else ""


static func art_for(sprite_key: String) -> String:
	if sprite_key.begins_with("mob.") or sprite_key.begins_with("mount.") or sprite_key.begins_with("pet."):
		return sprite_key
	var name := sprite_key.get_file()  # "creature/boar" -> "boar"
	return "mob." + ALIASES.get(name, name)


## Row for walking in a protocol facing (rows are back, left, front, right).
static func walk_row(protocol_facing: int) -> int:
	return {0: 2, 1: 1, 2: 3, 3: 0}[protocol_facing]


## Pixels under the water where you swim: those with the body of a person, as
## one. The smallest sheets include creatures just four pixels tall.
func water_depth() -> int:
	if _sprite == null:
		return 1
	if _is_person:
		return EntityView.SUBMERGE_PX
	var cell := _sprite.texture.get_width() / COLUMNS
	return maxi(1, (cell - 24) / 8)


## [param at_once]: it was already dead when we saw it, so it does not fall again.
func set_dead(value: bool, at_once: bool = false) -> void:
	if value != (_action == Action.DEATH):
		_start(Action.DEATH if value else Action.WALK)
		if value and at_once:
			_action_time = COLUMNS / ACTION_FPS
			_process(0.0)


func play_attack() -> void:
	if _action != Action.DEATH:
		_start(Action.ATTACK)


func play_hurt() -> void:
	if _action != Action.DEATH:
		_start(Action.HURT)


func _start(action: Action) -> void:
	_action = action
	_action_time = 0.0
	_process(0.0)


func _process(delta: float) -> void:
	if _fallback != null:
		_fallback.facing = facing
		return
	if _sprite == null:
		return  # its art has not been given yet: nothing to draw
	if _action != Action.WALK:
		_action_time += delta
		var frame := int(_action_time * ACTION_FPS)
		var count := 2 if _action == Action.HURT else COLUMNS
		if frame < count or _action == Action.DEATH:
			_sprite.frame_coords = Vector2i(mini(frame, count - 1), 4 * _action + walk_row(facing))
			return
		_action = Action.WALK
	if not moving:
		walked = 0.0
	var column := WalkCycle.frame(walked, _cycle_pixels, COLUMNS) if moving else 0
	_sprite.frame_coords = Vector2i(column, walk_row(facing))
