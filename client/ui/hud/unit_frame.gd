class_name UnitFrame
extends Control
## Player or target frame (WoW layout, our art): round portrait with the
## level, name in the faction colour, health bar and class resource bar.

var state: UnitState
var guid := 0
var _portrait: Texture2D
var _name := UiKit.dynamic_label("Name")
var _health_text := UiKit.dynamic_label("HealthText")


func setup(unit_state: UnitState, unit_guid: int) -> void:
	state = unit_state
	guid = unit_guid
	if not state.unit_changed.is_connected(_on_unit_changed):
		state.unit_changed.connect(_on_unit_changed)
	visible = guid != 0 and not state.unit(guid).is_empty()
	queue_redraw()


func _ready() -> void:
	custom_minimum_size = Vector2(170, 48)
	size = custom_minimum_size
	_name.position = Vector2(48, 2)
	_name.add_theme_font_size_override("font_size", UiTheme.size("font_small"))
	add_child(_name)
	_health_text.position = Vector2(50, 13)
	_health_text.add_theme_font_size_override("font_size", UiTheme.size("font_small"))
	add_child(_health_text)


func _on_unit_changed(changed: int) -> void:
	if changed == guid:
		visible = not state.unit(guid).is_empty()
		queue_redraw()


func _draw() -> void:
	var u := state.unit(guid) if state != null else {}
	if u.is_empty():
		return
	var portrait := float(UiTheme.size("portrait"))
	draw_style_box(UiTheme.panel_style(), Rect2(Vector2(portrait / 2, 4), Vector2(size.x - portrait / 2, 40)))
	var center := Vector2(portrait / 2 + 2, portrait / 2 + 4)
	draw_circle(center, portrait / 2 + 1, UiTheme.color("panel_border_light"))
	draw_circle(center, portrait / 2 - 1, UiTheme.faction_color(u["faction"]).darkened(0.55))
	var path: String = u.get("portrait_path", "")
	_portrait = load(path) if path != "" and ResourceLoader.exists(path) else null
	if _portrait != null:
		draw_texture_rect(_portrait, Rect2(center - Vector2(16, 16), Vector2(32, 32)), false)
	else:
		draw_circle(center + Vector2(0, -3), 7, UiTheme.color("text_dim"))
		draw_rect(Rect2(center + Vector2(-9, 5), Vector2(18, 8)), UiTheme.color("text_dim"))
	# Level badge.
	draw_circle(center + Vector2(-14, 14), 8, UiTheme.color("panel"))
	draw_string(get_theme_default_font(), center + Vector2(-23, 18), str(u["level"]), HORIZONTAL_ALIGNMENT_CENTER, 18, UiTheme.size("font_small"), UiTheme.color("gold"))
	var bar_x := 48.0
	var bar_w := size.x - bar_x - 6
	_bar(Rect2(bar_x, 16, bar_w, UiTheme.size("bar_height") + 2), float(u["health"]) / u["health_max"], UiTheme.color("health"), UiTheme.color("health_bg"))
	if u["power_type"] != UnitState.POWER_NONE:
		_bar(Rect2(bar_x, 29, bar_w, UiTheme.size("bar_height")), float(u["power"]) / u["power_max"], UiTheme.power_color(u["power_type"]), UiTheme.color("power_bg"))
	_name.text = u["name"]
	_name.modulate = UiTheme.faction_color(u["faction"])
	_health_text.text = "%d / %d" % [u["health"], u["health_max"]]


func _bar(rect: Rect2, ratio: float, fill: Color, back: Color) -> void:
	draw_rect(rect, back)
	draw_rect(Rect2(rect.position, Vector2(rect.size.x * clampf(ratio, 0, 1), rect.size.y)), fill)
	draw_rect(rect, UiTheme.color("panel_border"), false, 1.0)
