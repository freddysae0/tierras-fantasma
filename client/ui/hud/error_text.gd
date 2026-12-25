class_name ErrorText
extends VBoxContainer
## The signs at the top centre for what the server refuses ("Estás demasiado
## lejos"), as WoW's error frame, carried by the Herald: they fade after a few
## seconds and the same message is not stacked twice.

## A message arrives: its colour token and the width of its sign.
signal shown(color_token: String, width: float)

const SECONDS := 3.0
const MAX_LINES := 2  # more would push the numbers of the fight too far
const SIGN_MARGIN := 2
## The place of the messages stays reserved this long once they have gone: if
## another one comes, the names around do not blink.
const LINGER_SECONDS := 0.5
## Width of the place that is always theirs: nearly all the messages fit.
const USUAL_WIDTH := 240.0

## What the messages take up, in our coordinates, and for how long they have
## needed less.
var _area := Rect2()
var _loose_seconds := 0.0


func show_message(text_key: String, color_token: String = "error") -> void:
	for child in get_children():
		if child is Label and child.text == text_key:
			child.set_meta("age", 0.0)
			shown.emit(color_token, child.get_combined_minimum_size().x)
			return
	var l := Label.new()
	l.text = text_key
	l.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	l.add_theme_color_override("font_color", _ink_for(color_token))
	l.add_theme_stylebox_override("normal", _sign())
	l.set_meta("age", 0.0)
	l.size_flags_horizontal = Control.SIZE_SHRINK_CENTER
	add_child(l)
	shown.emit(color_token, l.get_combined_minimum_size().x)
	while get_child_count() > MAX_LINES:
		get_child(0).free()
	_area = _area.merge(_needed()) if _area.has_area() else _needed()


## The colours of the texts are for dark backs; these, for vellum.
static func _ink_for(color_token: String) -> Color:
	match color_token:
		"error": return UiTheme.color("sign_error")
		"gold": return UiTheme.color("sign_gold")
	return UiTheme.color(color_token).darkened(0.55)


static func _sign() -> StyleBoxFlat:
	var s := Ink.style(UiTheme.color("vellum"), 6, UiTheme.size("ink")).duplicate() as StyleBoxFlat
	s.content_margin_left = 10
	s.content_margin_right = 10
	s.content_margin_top = SIGN_MARGIN + 1
	s.content_margin_bottom = SIGN_MARGIN - 1
	return s


## The place the messages take on screen, for the world to write nothing
## there; empty if there are none. It does not get smaller with each one that
## goes, only after a moment.
func taken_area() -> Rect2:
	return get_global_transform_with_canvas() * _area if _area.has_area() else Rect2()


## The place where they come out, with messages or without: whatever keeps
## away from it does not have to move when one arrives.
func usual_area() -> Rect2:
	var line := get_theme_default_font().get_height(get_theme_default_font_size()) + SIGN_MARGIN * 2.0
	var height := MAX_LINES * line + (MAX_LINES - 1) * get_theme_constant("separation")
	return get_global_transform_with_canvas() * Rect2((custom_minimum_size.x - USUAL_WIDTH) / 2.0, 0.0, USUAL_WIDTH, height)


## Worked out from the texts: the lines are not laid out until the frame ends.
func _needed() -> Rect2:
	var wide := 0.0
	var high := 0.0
	for child: Control in get_children():
		var line := child.get_combined_minimum_size()
		wide = maxf(wide, line.x)
		high += line.y + (get_theme_constant("separation") if high > 0.0 else 0)
	return Rect2((maxf(custom_minimum_size.x, wide) - wide) / 2.0, 0.0, wide, high)


func _process(delta: float) -> void:
	for child in get_children():
		var age: float = child.get_meta("age") + delta
		child.set_meta("age", age)
		child.modulate.a = clampf((SECONDS - age) / 0.5, 0.0, 1.0)
		if age >= SECONDS:
			child.queue_free()
	var needed := _needed()
	_loose_seconds = _loose_seconds + delta if needed != _area else 0.0
	if _loose_seconds >= LINGER_SECONDS:
		_area = needed
