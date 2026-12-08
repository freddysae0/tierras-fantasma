class_name EntityView
extends Node2D
## A character or creature in the world (provisional look until C6).
## Remote entities are drawn about 100 ms behind the server, interpolating
## between the last positions received, so they move smoothly even with
## irregular packets. The local player is moved by LocalPlayer instead.

const INTERPOLATION_DELAY_MS := 100
const MAX_SNAPSHOTS := 20

var guid := 0
var fields := {}
var is_local := false
var _preview: Node2D  # LpcCharacter (players) or MobSprite (creatures): both have facing and moving
var _name_label: Label
var _snapshots: Array = []  # [msec, Vector2 tiles, facing]
## Positions change every server tick (50 ms) but frames are drawn at 60 fps:
## a unit counts as walking while it moved in the last MOVING_HOLD_MS, so the
## walk animation does not flicker between standing and walking frames.
const MOVING_HOLD_MS := 150
var _last_moved_msec := -100000
var dead := false
var lootable := false
var ghost := false
## Quest giver marker ("!" or "?", colour token), empty if none (16).
var quest_marker: Array = []


func setup(create_fields: Dictionary, local: bool) -> void:
	fields = create_fields
	guid = create_fields["guid"]
	is_local = local
	name = "Entity_%d" % guid
	var tiles := Vector2(create_fields["x"], create_fields["y"])
	position = tiles * TerrainData.TILE_PIXELS
	_snapshots.append([Time.get_ticks_msec(), tiles, create_fields["facing"]])
	if create_fields["type"] == Opcodes.ObjectType.OBJECT_CREATURE:
		var mob := MobSprite.new()
		mob.setup(create_fields["template_id"])
		_preview = mob
	else:
		var character := LpcCharacter.new()
		character.setup(create_fields["race_id"], create_fields)
		_preview = character
	_preview.facing = create_fields["facing"]
	add_child(_preview)
	_name_label = Label.new()
	_name_label.auto_translate_mode = Node.AUTO_TRANSLATE_MODE_DISABLED
	_name_label.text = create_fields["name"]
	_name_label.add_theme_font_size_override("font_size", UiTheme.size("font_small"))
	_name_label.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	_name_label.size = Vector2(120, 12)
	_name_label.position = Vector2(-60, -66)
	var faction: int = create_fields["faction"]
	_name_label.modulate = UiKit.FACTION_COLORS.get(faction, Color(1.0, 0.9, 0.5))
	add_child(_name_label)


## A new server position (SMSG_MOVE_UPDATE).
func push_snapshot(x: float, y: float, facing: int) -> void:
	_snapshots.append([Time.get_ticks_msec(), Vector2(x, y), facing])
	if _snapshots.size() > MAX_SNAPSHOTS:
		_snapshots.pop_front()


## Local player: placed directly from the prediction.
func set_local_position(tiles: Vector2, facing: int) -> void:
	_place((tiles * TerrainData.TILE_PIXELS).round())
	_preview.facing = facing


func _process(_delta: float) -> void:
	if lootable:
		queue_redraw()
	if is_local or _snapshots.is_empty() or dead:
		return
	var render_time := Time.get_ticks_msec() - INTERPOLATION_DELAY_MS
	var from: Array = _snapshots[0]
	var to: Array = _snapshots[0]
	for s in _snapshots:
		if s[0] <= render_time:
			from = s
		else:
			to = s
			break
	if to == from or to[0] == from[0]:
		to = from
	var t := 0.0 if to == from else clampf(float(render_time - from[0]) / float(to[0] - from[0]), 0.0, 1.0)
	var tiles: Vector2 = (from[1] as Vector2).lerp(to[1], t)
	_place((tiles * TerrainData.TILE_PIXELS).round())
	_preview.facing = to[2]


func _place(new_position: Vector2) -> void:
	var now := Time.get_ticks_msec()
	if new_position != position:
		_last_moved_msec = now
	position = new_position
	_preview.moving = now - _last_moved_msec < MOVING_HOLD_MS


## Creature template info (08): the real name, subname and art.
func apply_creature_template(t: Dictionary) -> void:
	if t.is_empty() or not (_preview is MobSprite):
		return
	(_preview as MobSprite).setup(fields["template_id"], t.get("sprite_key", ""))
	var name_text: String = t["name"]
	if String(t.get("subname", "")) != "":
		name_text += "
<%s>" % t["subname"]
	var rank_key: String = CreatureCache.RANK_KEYS.get(int(t.get("rank", 0)), "")
	if rank_key != "":
		name_text += " (%s)" % tr(rank_key)
	_name_label.text = name_text


## Dead units lie grey (07); a corpse we can loot sparkles (12).
func set_dead(is_dead: bool) -> void:
	dead = is_dead
	_preview.modulate = Color(0.45, 0.45, 0.45) if dead else Color.WHITE
	_preview.rotation_degrees = 90.0 if dead and _preview is MobSprite else 0.0
	_preview.moving = false
	queue_redraw()


func set_lootable(can_loot: bool) -> void:
	lootable = can_loot
	queue_redraw()


## Our ghost (07): translucent and grey.
func set_ghost(is_ghost: bool) -> void:
	ghost = is_ghost
	_preview.modulate = Color(0.75, 0.85, 1.0, 0.55) if ghost else Color.WHITE


func set_quest_marker(marker: Array) -> void:
	quest_marker = marker
	queue_redraw()


func _draw() -> void:
	if not quest_marker.is_empty():
		var font: Font = UiTheme.title_font() if UiTheme.title_font() != null else ThemeDB.fallback_font
		draw_string(font, Vector2(-6, -70), quest_marker[0], HORIZONTAL_ALIGNMENT_CENTER, 12, UiTheme.size("font_title"), UiTheme.color(quest_marker[1]))
	if lootable:
		var pulse := 0.6 + 0.4 * sin(Time.get_ticks_msec() / 200.0)
		draw_circle(Vector2(0, -8), 3, Color(1.0, 0.9, 0.4, pulse))
		draw_circle(Vector2(6, -14), 2, Color(1.0, 0.95, 0.6, pulse))


## The position in tiles where it is drawn now.
func tile_position() -> Vector2:
	return position / TerrainData.TILE_PIXELS
