class_name XpBar
extends Control
## The road to the next level: a snail with a lance walks it, dragging the
## experience behind, towards the castle of the next level. The rested bonus
## shows ahead in another colour (as in WoW).

const MILESTONES := 10
const SNAIL := Vector2(56, 29.3)
const CASTLE := Vector2(34, 37.4)
## How much of what is left the snail walks per second: it is a snail.
const PACE := 2.5

var state: UnitState
var _label := UiKit.dynamic_label("Label")
var _snail := Ink.art("snail")
var _castle := Ink.art("castle")
var _walked := -1.0  # what it shows, 0 to 1; -1: not placed yet


func setup(unit_state: UnitState) -> void:
	state = unit_state
	state.xp_changed.connect(_on_changed)


func _init() -> void:
	texture_filter = CanvasItem.TEXTURE_FILTER_LINEAR_WITH_MIPMAPS


func _ready() -> void:
	_label.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	_label.vertical_alignment = VERTICAL_ALIGNMENT_CENTER
	UiKit.inked(_label)
	add_child(_label)


func ratio() -> float:
	return clampf(float(state.xp) / state.xp_to_next, 0.0, 1.0)


func _on_changed() -> void:
	if _walked < 0.0 or ratio() < _walked:  # just arrived, or a new level: from the start
		_walked = ratio() if _walked < 0.0 else 0.0
	_label.size = size
	_label.text = tr("HUD_XP").format({"level": state.level, "xp": state.xp, "next": state.xp_to_next})
	queue_redraw()


func _process(delta: float) -> void:
	if state != null and _walked >= 0.0 and not is_equal_approx(_walked, ratio()):
		_walked = lerpf(_walked, ratio(), minf(1.0, delta * PACE))
		if absf(_walked - ratio()) < 0.001:
			_walked = ratio()
		queue_redraw()


## Where the snail is: its nose is at the end of the experience, and it never
## leaves the road.
func snail_rect() -> Rect2:
	var nose := lerpf(SNAIL.x * 0.72, size.x - CASTLE.x * 0.6, maxf(_walked, 0.0))
	return Rect2(Vector2(nose - SNAIL.x * 0.72, -SNAIL.y + 4.0), SNAIL)


func _draw() -> void:
	if state == null:
		return
	var rect := Rect2(Vector2.ZERO, size)
	var walked := maxf(_walked, 0.0)
	var radius := size.y / 2.0
	draw_style_box(Ink.style(UiTheme.color("xp_bg"), radius), rect)
	var rested := minf(1.0, float(state.xp + state.rest_xp) / state.xp_to_next)
	if state.rest_xp > 0:
		draw_style_box(Ink.style(UiTheme.color("xp_rested"), radius), Rect2(0, 0, maxf(size.y, size.x * rested), size.y))
	if walked > 0.0:
		var wide := maxf(size.y, size.x * walked)
		draw_style_box(Ink.style(UiTheme.color("xp"), radius), Rect2(0, 0, wide, size.y))
		if wide > size.y * 1.5:
			draw_line(Vector2(radius, 4.5), Vector2(wide - radius, 4.5), Color(1, 1, 1, 0.4), 2.0, true)
	for i in range(1, MILESTONES):
		var x := size.x * i / MILESTONES
		draw_line(Vector2(x, 0), Vector2(x, size.y), Color(UiTheme.color("ink"), 0.45), 1.5)
	draw_style_box(Ink.style(Color.TRANSPARENT, radius, UiTheme.size("ink")), rect)
	if _castle != null:
		draw_texture_rect(_castle, Rect2(Vector2(size.x - CASTLE.x + 8.0, 3.0 - CASTLE.y + 4.0), CASTLE), false)
	if _snail != null:
		draw_texture_rect(_snail, snail_rect(), false)
