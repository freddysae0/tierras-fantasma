class_name PortraitView
extends Control
## A portrait in its frame. With [member alive], it breathes and blinks.

const SKY := 0.05  # of the drawing: what is empty over the tallest head
const BLINK_EVERY := 4.6
const BLINK := 0.13
const CORNER := 14.0
const FACE := Rect2(0.13, 0.12, 0.74, 0.0)  # of the drawing, seen when only the face is shown

## Only the face, for the small ones.
var only_face := false
var alive := false:
	set(value):
		alive = value
		set_process(value)
		_inside.queue_redraw()
## Someone who is not there any more: in grey and with its eyes shut.
var gone := false
var frame_color := UiTheme.color("ink")
var corner := CORNER
var _race := 1
var _look := {}
var _time := 0.0
var _inside := Control.new()
var _picture := Control.new()
var _back := GradientTexture2D.new()


func _init() -> void:
	name = "Portrait"
	mouse_filter = Control.MOUSE_FILTER_IGNORE
	_inside.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_inside.clip_children = CanvasItem.CLIP_CHILDREN_ONLY
	_inside.draw.connect(func() -> void: _inside.draw_style_box(Ink.style(Color.WHITE, corner - 2.0), Rect2(Vector2.ZERO, _inside.size)))
	add_child(UiKit.full_rect(_inside))
	_picture.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_picture.texture_filter = CanvasItem.TEXTURE_FILTER_LINEAR
	_picture.draw.connect(_draw_picture)
	_inside.add_child(UiKit.full_rect(_picture))
	_back.fill = GradientTexture2D.FILL_RADIAL
	_back.fill_from = Vector2(0.5, 0.36)
	_back.fill_to = Vector2(0.5, 1.1)
	set_process(false)
	resized.connect(_place)


func show_character(race: int, look: Dictionary) -> void:
	_race = race
	_look = look
	var gradient := Gradient.new()
	var colours := PortraitArt.backdrop(race)
	gradient.colors = PackedColorArray([colours[0], colours[1]])
	_back.gradient = gradient
	_picture.queue_redraw()


func _place() -> void:
	_inside.offset_left = 2
	_inside.offset_top = 2
	_inside.offset_right = -2
	_inside.offset_bottom = -2
	_inside.queue_redraw()
	queue_redraw()


func _process(delta: float) -> void:
	_time += delta
	_picture.queue_redraw()


func _draw() -> void:
	draw_style_box(Ink.style(frame_color, corner), Rect2(Vector2.ZERO, size))


func _draw_picture() -> void:
	var room := _picture.size
	if room.x < 1.0 or room.y < 1.0:
		return
	_picture.draw_texture_rect(_back, Rect2(Vector2.ZERO, room), false)
	var whole: Array = PortraitArt.data()["size"]
	var part := Rect2(0, 0, whole[0], whole[1])
	if only_face:
		part = Rect2(whole[0] * FACE.position.x, whole[1] * FACE.position.y, whole[0] * FACE.size.x, 0)
		part.size.y = part.size.x * room.y / room.x
	var zoom := maxf(room.x / part.size.x, room.y / part.size.y)
	var asleep := gone or (alive and fmod(_time, BLINK_EVERY) > BLINK_EVERY - BLINK)
	# As many pixels as the screen has, or it would be blurred.
	var sharp := maxf(1.0, get_viewport().get_screen_transform().get_scale().y) if is_inside_tree() else 1.0
	var picture := PortraitArt.picture(_race, _look, roundi(whole[1] * zoom * sharp), asleep)
	if picture == null:
		return
	var breath := sin(_time * 1.6) * 0.004 if alive else 0.0
	var extent := Vector2(whole[0], whole[1]) * zoom * Vector2(1.0, 1.0 + breath)
	var at := Vector2((room.x - part.size.x * zoom) / 2.0, 0.0) - part.position * zoom
	if not only_face:
		at.y = -minf(extent.y - room.y, extent.y * SKY)  # in a wide frame, the head and not the belt
	_picture.draw_texture_rect(picture, Rect2(at, extent), false, Color(0.55, 0.55, 0.62) if gone else Color.WHITE)
