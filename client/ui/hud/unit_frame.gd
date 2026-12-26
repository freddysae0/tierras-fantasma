class_name UnitFrame
extends Control
## Player or target frame (WoW layout, our art): a portrait whose head comes
## out of its ring, the seal with the level, the name, the health bar and the
## class resource bar. Ours has the colour of our faction; the target's, the
## one of its name in the world (UnitRelation), and is mirrored: its portrait
## is on the right and it says how the creature is taking it.

## The narrowest and the widest it can get with a long name.
const MIN_WIDTH := 220.0
const MAX_WIDTH := 290.0
const HEIGHT := 76.0
const MARGIN := 4.0  # room for the seal at the edge
const HEALTH_HEIGHT := 19.0
const POWER_HEIGHT := 13.0
const NAME_HEIGHT := 21.0
const POWER_PART := 0.78  # of the width of the health bar
const SEAL_RADIUS := 11.0
## Under this part of its health, it sweats.
const HURT := 0.25
## From this part of its health up, each mood of a creature.
const MOODS: Array = [[0.66, "HUD_MOOD_CALM"], [0.33, "HUD_MOOD_ANNOYED"], [0.0001, "HUD_MOOD_SORRY"], [0.0, "HUD_MOOD_DEAD"]]

var state: UnitState
var guid := 0
var mirrored := false
var _portrait: Texture2D
## Where to take the drawing of the units from.
var view: WorldView
var portrait := UnitPortrait.new()
var _badge := Control.new()  # over the portrait
var _name := UiKit.dynamic_label("Name")
var _health_text := UiKit.dynamic_label("HealthText")
var _mood_hidden := false
var _mood := UiKit.dynamic_label("Mood")


func setup(unit_state: UnitState, unit_guid: int) -> void:
	state = unit_state
	guid = unit_guid
	if not state.unit_changed.is_connected(_on_unit_changed):
		state.unit_changed.connect(_on_unit_changed)
	visible = guid != 0 and not state.unit(guid).is_empty()
	_show_texts()


func _ready() -> void:
	custom_minimum_size = Vector2(MIN_WIDTH, HEIGHT)
	size = custom_minimum_size
	add_child(portrait)
	_badge.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_badge.draw.connect(_draw_badge)
	add_child(_badge)
	_name.clip_text = true
	UiTheme.style_title(_name)
	UiKit.inked(_name)
	add_child(_name)
	_health_text.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	_health_text.vertical_alignment = VERTICAL_ALIGNMENT_CENTER
	UiKit.inked(_health_text)
	add_child(_health_text)
	_mood.modulate = UiTheme.color("neutral")
	UiKit.inked(_mood)
	add_child(_mood)


func _on_unit_changed(changed: int) -> void:
	if changed == guid:
		visible = not state.unit(guid).is_empty()
		_show_texts()


## The frame is as wide as the name needs.
func _show_texts() -> void:
	var u := state.unit(guid)
	queue_redraw()
	_badge.queue_redraw()
	if u.is_empty() or not is_inside_tree():
		return
	_name.text = u["name"]
	_name.modulate = _color_of(u)
	_health_text.text = "%d / %d" % [u["health"], u["health_max"]]
	var name_width := _name.get_theme_font("font").get_string_size(_name.text, HORIZONTAL_ALIGNMENT_LEFT, -1, UiTheme.size("font_title")).x
	size.x = clampf(ceilf(name_width) + _diameter() + 18.0, MIN_WIDTH, MAX_WIDTH)
	var bars := health_rect()
	_name.position = Vector2(bars.position.x + (2.0 if mirrored else 12.0), 0)
	_name.size = Vector2(bars.size.x - 14.0, NAME_HEIGHT)
	_health_text.position = bars.position
	_health_text.size = bars.size
	var mood := mood_key(u)
	_mood.visible = mood != "" and not _mood_hidden
	_mood.text = tr(mood) if mood != "" else ""
	_mood.position = Vector2(6, bars.end.y + 2.0)


## What it is casting goes in the same place.
func hide_mood(hidden: bool) -> void:
	if hidden != _mood_hidden:
		_mood_hidden = hidden
		_mood.visible = _mood.text != "" and not hidden


## How a creature takes the blows ("" for players and for our friends).
static func mood_key(u: Dictionary) -> String:
	if u["type"] != Opcodes.ObjectType.OBJECT_CREATURE or u["relation"] not in [UnitRelation.Kind.HOSTILE, UnitRelation.Kind.NEUTRAL]:
		return ""
	var ratio: float = float(u["health"]) / u["health_max"]
	for mood: Array in MOODS:
		if ratio >= mood[0]:
			return mood[1]
	return MOODS.back()[1]


func _color_of(u: Dictionary) -> Color:
	return UiTheme.faction_color(u["faction"]) if guid == state.my_guid else UnitRelation.color(u["relation"])


static func _diameter() -> float:
	return float(UiTheme.size("portrait"))


func portrait_center() -> Vector2:
	var away := MARGIN + _diameter() / 2.0
	return Vector2(size.x - away if mirrored else away, HEIGHT - _diameter() / 2.0 - 3.0)


## The bar goes under the ring of the portrait.
func health_rect() -> Rect2:
	var hidden := 8.0
	var wide := size.x - MARGIN - _diameter() + hidden
	return Rect2(0.0 if mirrored else size.x - wide, NAME_HEIGHT + 1.0, wide, HEALTH_HEIGHT)


## Everybody has their own drawing, and it can arrive later than the unit.
func _process(_delta: float) -> void:
	var e: EntityView = view.views.get(guid) if view != null else null
	if portrait.follow(e):
		queue_redraw()
	if visible and _ratio() < HURT:
		_badge.queue_redraw()  # the drops fall


func _ratio() -> float:
	var u := state.unit(guid) if state != null else {}
	return 1.0 if u.is_empty() else float(u["health"]) / u["health_max"]


func _draw() -> void:
	var u := state.unit(guid) if state != null else {}
	if u.is_empty():
		return
	var health := health_rect()
	Ink.bar(self, health, float(u["health"]) / u["health_max"], UiTheme.color("health" if guid == state.my_guid or u["relation"] == UnitRelation.Kind.ALLY else "health_foe"), UiTheme.color("bar_back"))
	if u["power_type"] != UnitState.POWER_NONE:
		var wide := health.size.x * POWER_PART
		var x := health.end.x - wide - health.size.x * (1.0 - POWER_PART) if not mirrored else 0.0
		Ink.bar(self, Rect2(x, health.end.y + 3.0, wide, POWER_HEIGHT), float(u["power"]) / u["power_max"], UiTheme.power_color(u["power_type"]), UiTheme.color("bar_back"))
	var center := portrait_center()
	var radius := _diameter() / 2.0
	var ink := UiTheme.color("ink")
	draw_circle(center + Vector2(0, 3), radius, ink, true, -1.0, true)
	draw_circle(center, radius, ink, true, -1.0, true)
	if portrait.entity != null and portrait.entity.is_player():
		draw_circle(center, radius - 2.5, PortraitArt.backdrop(portrait.entity.fields["race_id"])[0], true, -1.0, true)
	else:
		draw_circle(center, radius - 2.5, UiTheme.color("portrait_sky"), true, -1.0, true)
		var ground := PackedVector2Array()
		for i in 21:
			ground.append(center + Vector2.from_angle(lerpf(0.12, PI - 0.12, i / 20.0)) * (radius - 2.5))
		draw_colored_polygon(ground, UiTheme.color("portrait_ground"))
	Ink.ring(self, center, radius - 4.0, PI, TAU, _color_of(u), 3.5)
	portrait.position = center - portrait.middle()
	var path: String = u.get("portrait_path", "")
	_portrait = load(path) if path != "" and ResourceLoader.exists(path) else null
	if portrait.entity != null and not portrait.provisional:
		pass  # its own drawing, or nothing until its art arrives
	elif _portrait != null:
		draw_texture_rect(_portrait, Rect2(center - Vector2(16, 16), Vector2(32, 32)), false)
	else:
		draw_circle(center + Vector2(0, -4), 9, UiTheme.color("text_dim"), true, -1.0, true)
		draw_circle(center + Vector2(0, 15), 12, UiTheme.color("text_dim"), true, -1.0, true)


## The near half of the ring, which holds the body, the seal, the sweat and
## the halo.
func _draw_badge() -> void:
	var u := state.unit(guid) if state != null else {}
	if u.is_empty():
		return
	var center := portrait_center()
	var radius := _diameter() / 2.0
	Ink.ring(_badge, center, radius - 1.2, 0.0, PI, UiTheme.color("ink"), 2.8)
	Ink.ring(_badge, center, radius - 4.0, 0.0, PI, _color_of(u), 3.5)
	var seal := center + Vector2(radius * (0.72 if mirrored else -0.72), radius * 0.74)
	Ink.star(_badge, seal, SEAL_RADIUS, _color_of(u).darkened(0.35))
	Ink.text(_badge, get_theme_default_font(), seal, str(u["level"]), UiTheme.size("font"))
	if u["health"] <= 0:
		_badge.draw_circle(center, radius - 5.5, Color(UiTheme.color("portrait_dead"), 0.6), true, -1.0, true)
		_draw_halo(center + Vector2(0, -radius - 1.0))
	elif _ratio() < HURT:
		_draw_sweat(center, radius)


func _draw_halo(at: Vector2) -> void:
	var points := PackedVector2Array()
	for i in 33:
		points.append(at + Vector2(cos(TAU * i / 32.0) * 13.0, sin(TAU * i / 32.0) * 4.0))
	_badge.draw_polyline(points, UiTheme.color("ink"), 5.5, true)
	_badge.draw_polyline(points, UiTheme.color("gold"), 2.5, true)


func _draw_sweat(center: Vector2, radius: float) -> void:
	for i in 2:
		var fall := fmod(Time.get_ticks_msec() / 900.0 + i * 0.5, 1.0)
		var at := center + Vector2((-0.62 if i == 0 else 0.62) * radius, radius * lerpf(-0.75, 0.15, fall))
		var drop := PackedVector2Array([at + Vector2(0, -6)])
		for step in 9:
			drop.append(at + Vector2.from_angle(lerpf(-0.35, PI + 0.35, step / 8.0)) * 3.2)
		Ink.shape(_badge, drop, UiTheme.color("sweat"), 1.5)
