class_name SealButton
extends BaseButton
## Closes a window: the wax seal of the Seal, or a tear for the Veil. It hangs
## over the corner of the window, as if it held it.

const RADIUS := 13.0
const TEAR: PackedVector2Array = [Vector2(0, -16), Vector2(5, -8), Vector2(12, -4), Vector2(8, 3), Vector2(10, 9), Vector2(0, 16),
	Vector2(-5, 8), Vector2(-12, 5), Vector2(-8, -2), Vector2(-10, -9)]


func _init(on_pressed: Callable) -> void:
	name = "Close"
	focus_mode = Control.FOCUS_NONE
	custom_minimum_size = Vector2(RADIUS * 2, 0)
	tooltip_text = "COMMON_CLOSE"
	pressed.connect(on_pressed)
	for change in [mouse_entered, mouse_exited, button_down, button_up]:
		change.connect(queue_redraw)


## Out of its place in the title bar, up and to the right.
func center() -> Vector2:
	return Vector2(size.x - 1, 1)


func _has_point(point: Vector2) -> bool:
	return point.distance_to(center()) <= RADIUS + 2


func _draw() -> void:
	var at := center() + Vector2(0, 1 if button_pressed or get_draw_mode() == DRAW_PRESSED else 0)
	var of_veil: bool = GameData.faction_of(int(Game.session.get("character", {}).get("race_id", 1))) == GameData.FACTION_VEIL
	var fill := UiTheme.color("xp" if of_veil else "seal_wax")
	if is_hovered():
		fill = fill.lightened(0.18)
	if of_veil:
		Ink.shape(self, Transform2D(0, at) * TEAR, fill)
	else:
		Ink.star(self, at, RADIUS, fill)
	for way: float in [1.0, -1.0]:
		draw_line(at + Vector2(-4, -4 * way), at + Vector2(4, 4 * way), UiTheme.color("text"), 3.0, true)
