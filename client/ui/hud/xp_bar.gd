class_name XpBar
extends Control
## Experience bar along the bottom: progress to the next level, and the rested
## bonus shown ahead in another colour (as in WoW).

var state: UnitState
var _label := UiKit.dynamic_label("Label")


func setup(unit_state: UnitState) -> void:
	state = unit_state
	state.xp_changed.connect(queue_redraw)


func _ready() -> void:
	_label.add_theme_font_size_override("font_size", UiTheme.size("font_small"))
	_label.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	add_child(_label)


func _draw() -> void:
	if state == null:
		return
	var rect := Rect2(Vector2.ZERO, size)
	draw_rect(rect, UiTheme.color("xp_bg"))
	var ratio := float(state.xp) / state.xp_to_next
	var rested := minf(1.0, float(state.xp + state.rest_xp) / state.xp_to_next)
	draw_rect(Rect2(0, 0, size.x * rested, size.y), UiTheme.color("xp_rested").darkened(0.4))
	draw_rect(Rect2(0, 0, size.x * ratio, size.y), UiTheme.color("xp"))
	for i in range(1, 20):  # 20 segments, like the classic bar
		draw_line(Vector2(size.x * i / 20.0, 0), Vector2(size.x * i / 20.0, size.y), UiTheme.color("panel"), 1.0)
	draw_rect(rect, UiTheme.color("panel_border"), false, 1.0)
	_label.size = Vector2(size.x, 12)
	_label.position = Vector2(0, -15)
	_label.text = tr("HUD_XP").format({"level": state.level, "xp": state.xp, "next": state.xp_to_next})
