class_name UnitFrame
extends Control
## Player or target frame (WoW layout, our art): round portrait with the
## level, name, health bar and class resource bar. Ours has the colour of our
## faction; the target's, the one of its name in the world (UnitRelation).

## Width without counting a long name, and the widest it can get.
const MIN_WIDTH := 170.0
const MAX_WIDTH := 260.0
const TEXT_X := 48.0
const HEALTH_BAR := Rect2(TEXT_X, 19, 0, 13)

var state: UnitState
var guid := 0
var _portrait: Texture2D
## Where to take the drawing of creatures and NPCs from (the target's frame).
var view: WorldView
var portrait := UnitPortrait.new()
var _badge := Control.new()  # over the portrait
var _name := UiKit.dynamic_label("Name")
var _health_text := UiKit.dynamic_label("HealthText")


func setup(unit_state: UnitState, unit_guid: int) -> void:
	state = unit_state
	guid = unit_guid
	if not state.unit_changed.is_connected(_on_unit_changed):
		state.unit_changed.connect(_on_unit_changed)
	visible = guid != 0 and not state.unit(guid).is_empty()
	_show_texts()


func _ready() -> void:
	custom_minimum_size = Vector2(MIN_WIDTH, 48)
	size = custom_minimum_size
	add_child(portrait)
	_badge.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_badge.draw.connect(_draw_badge)
	add_child(_badge)
	_name.position = Vector2(TEXT_X, 5)
	_name.clip_text = true
	_name.add_theme_font_size_override("font_size", UiTheme.size("font_small"))
	add_child(_name)
	_health_text.position = HEALTH_BAR.position
	_health_text.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	_health_text.add_theme_font_size_override("font_size", UiTheme.size("font_small"))
	add_child(_health_text)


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
	var name_width := _name.get_theme_font("font").get_string_size(_name.text, HORIZONTAL_ALIGNMENT_LEFT, -1, UiTheme.size("font_small")).x
	size.x = clampf(ceilf(name_width) + TEXT_X + 6, MIN_WIDTH, MAX_WIDTH)
	_name.size = Vector2(size.x - TEXT_X - 6, 12)
	_health_text.size = Vector2(size.x - TEXT_X - 6, HEALTH_BAR.size.y)


func _color_of(u: Dictionary) -> Color:
	return UiTheme.faction_color(u["faction"]) if guid == state.my_guid else UnitRelation.color(u["relation"])


static func _portrait_center() -> Vector2:
	var diameter := float(UiTheme.size("portrait"))
	return Vector2(diameter / 2 + 2, diameter / 2 + 4)


## Players have the picture of their race; the others, their own drawing. Its
## art can arrive later than the unit.
func _process(_delta: float) -> void:
	var e: EntityView = view.views.get(guid) if view != null else null
	if e != null and e.fields["type"] == Opcodes.ObjectType.OBJECT_PLAYER:
		e = null
	if portrait.follow(e):
		queue_redraw()


func _draw() -> void:
	var u := state.unit(guid) if state != null else {}
	if u.is_empty():
		return
	var diameter := float(UiTheme.size("portrait"))
	draw_style_box(UiTheme.panel_style(), Rect2(Vector2(diameter / 2, 4), Vector2(size.x - diameter / 2, 40)))
	var center := _portrait_center()
	draw_circle(center, diameter / 2 + 1, UiTheme.color("panel_border_light"))
	draw_circle(center, diameter / 2 - 1, _color_of(u).darkened(0.55))
	portrait.position = center - portrait.size / 2
	var path: String = u.get("portrait_path", "")
	_portrait = load(path) if path != "" and ResourceLoader.exists(path) else null
	if portrait.entity != null and not portrait.provisional:
		pass  # its own drawing, or nothing until its art arrives
	elif _portrait != null:
		draw_texture_rect(_portrait, Rect2(center - Vector2(16, 16), Vector2(32, 32)), false)
	else:
		draw_circle(center + Vector2(0, -3), 7, UiTheme.color("text_dim"))
		draw_rect(Rect2(center + Vector2(-9, 5), Vector2(18, 8)), UiTheme.color("text_dim"))
	var bar_w := size.x - TEXT_X - 6
	_bar(Rect2(HEALTH_BAR.position, Vector2(bar_w, HEALTH_BAR.size.y)), float(u["health"]) / u["health_max"], UiTheme.color("health"), UiTheme.color("health_bg"))
	if u["power_type"] != UnitState.POWER_NONE:
		_bar(Rect2(TEXT_X, 33, bar_w, UiTheme.size("bar_height")), float(u["power"]) / u["power_max"], UiTheme.power_color(u["power_type"]), UiTheme.color("power_bg"))


func _draw_badge() -> void:
	var u := state.unit(guid) if state != null else {}
	if u.is_empty():
		return
	var center := _portrait_center()
	_badge.draw_circle(center + Vector2(-14, 14), 8, UiTheme.color("panel"))
	_badge.draw_string(get_theme_default_font(), center + Vector2(-23, 18), str(u["level"]), HORIZONTAL_ALIGNMENT_CENTER, 18, UiTheme.size("font_small"), UiTheme.color("gold"))


func _bar(rect: Rect2, ratio: float, fill: Color, back: Color) -> void:
	draw_rect(rect, back)
	draw_rect(Rect2(rect.position, Vector2(rect.size.x * clampf(ratio, 0, 1), rect.size.y)), fill)
	draw_rect(rect, UiTheme.color("panel_border"), false, 1.0)
