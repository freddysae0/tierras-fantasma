class_name ObjectButton
extends Button
## A thing that opens a window (the helmet, the sack…), with its key on a tag
## under it. It hops when the mouse is over it.

const SIZE := Vector2(38, 52)
const PICTURE := 36.0
const TAG := Rect2(10.5, 36, 17, 15)
const HOP := 4.0

var action := ""
var _picture: Texture2D
var _lift := 0.0


func _init(art_name: String, text_key: String, action_name: String, on_pressed: Callable, node_name: String) -> void:
	name = node_name
	action = action_name
	tooltip_text = text_key
	custom_minimum_size = SIZE
	focus_mode = Control.FOCUS_NONE  # Space must not press the last clicked button
	texture_filter = CanvasItem.TEXTURE_FILTER_LINEAR_WITH_MIPMAPS
	_picture = Ink.art("object_" + art_name)
	for state in ["normal", "hover", "pressed", "disabled", "focus"]:
		add_theme_stylebox_override(state, StyleBoxEmpty.new())
	pressed.connect(on_pressed)


func _process(delta: float) -> void:
	var wanted := HOP if is_hovered() else 0.0
	if _lift != wanted:
		_lift = move_toward(_lift, wanted, delta * 40.0)
		queue_redraw()


## The key that does the same, as the player has it now.
func key_text() -> String:
	for event in InputMap.action_get_events(action) if InputMap.has_action(action) else []:
		if event is InputEventKey:
			return UiKit.key_name(event.physical_keycode if event.physical_keycode != 0 else event.keycode)
	return ""


func _draw() -> void:
	if _picture != null:
		draw_texture_rect(_picture, Rect2((size.x - PICTURE) / 2.0, -_lift, PICTURE, PICTURE), false)
	var key := key_text() if action != "" else "+"
	var font := get_theme_default_font()
	var font_size := UiTheme.size("font_small")
	var wide := maxf(TAG.size.x, font.get_string_size(key, HORIZONTAL_ALIGNMENT_LEFT, -1, font_size).x + 6.0)
	Ink.box(self, Rect2(TAG.get_center().x - wide / 2.0, TAG.position.y, wide, TAG.size.y), UiTheme.color("vellum"), 5, 0.0)
	var width := font.get_string_size(key, HORIZONTAL_ALIGNMENT_LEFT, -1, font_size).x
	draw_string(font, Vector2(TAG.get_center().x - width / 2.0, TAG.end.y - 4.0), key, HORIZONTAL_ALIGNMENT_LEFT, -1, font_size, UiTheme.color("ink"))
