class_name MenuSheet
extends Control
## The sheet of the base size, in the middle of the window, where a screen
## before the world puts its things; only what is behind it grows.

const SIZE := Vector2(960, 540)


func _init() -> void:
	name = "Sheet"
	mouse_filter = Control.MOUSE_FILTER_IGNORE
	size = SIZE


func _ready() -> void:
	(get_parent() as Control).resized.connect(_center)
	_center()


## In whole pixels, or the letters would be blurred.
func _center() -> void:
	position = (((get_parent() as Control).size - SIZE) / 2.0).round()


func put(control: Control, rect: Rect2) -> Control:
	control.position = rect.position
	control.size = rect.size
	add_child(control)
	return control


func put_button(button: BigButton, rect: Rect2, font_size := "font_sign") -> BigButton:
	button.add_theme_font_size_override("font_size", UiTheme.size(font_size))
	return put(button, rect)


## The line at the bottom where the game answers.
func put_status() -> Label:
	var status := UiKit.inked(UiKit.label("", "Status"))
	status.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	return put(status, Rect2(0, 517, SIZE.x, 18))


## A big title with ink around, centred in [param rect].
func put_title(text_key: String, rect: Rect2, font_size := "font_side") -> Label:
	var title := UiKit.inked(UiKit.label(text_key, "Title"))
	UiTheme.style_title(title)
	title.add_theme_font_size_override("font_size", UiTheme.size(font_size))
	title.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	return put(title, rect)
