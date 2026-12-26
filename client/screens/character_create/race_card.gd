class_name RaceCard
extends BaseButton
## A race to choose: an arched window with one of its people looking out and
## its name under it. It rises when the mouse is over it, and only then (or
## when it is the chosen one) its person breathes and blinks.

const SIZE := Vector2(98, 130)
const DROP := 4.0
const BORDER := 3.5
const PLATE := 27.0
const CORNER := 11.0
const FRAME := 4.0  # of gold, in the chosen one
const LIFT := 3.0
const CLOSER := 0.86  # part of the width of the drawing that is seen

var _alive := false
var _picture: Texture2D
var _asleep: Texture2D
var _time := 0.0
var _window := Control.new()
var _person := Control.new()
var _plate := Label.new()
var _raised := 0.0
var _background: Color


func _init(race: Dictionary, on_pressed: Callable) -> void:
	name = "Race" + String(race["code"]).capitalize()
	toggle_mode = true
	focus_mode = Control.FOCUS_NONE
	custom_minimum_size = SIZE
	size = SIZE
	pressed.connect(on_pressed)
	_window.clip_children = CanvasItem.CLIP_CHILDREN_ONLY
	_window.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_window.draw.connect(_draw_window)
	add_child(_window)
	_person.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_person.draw.connect(_draw_person)
	_window.add_child(_person)
	var id := int(race["race_id"])
	_picture = PortraitArt.picture(id, PortraitArt.signature(id), 460)
	_asleep = PortraitArt.picture(id, PortraitArt.signature(id), 460, true)
	texture_filter = CanvasItem.TEXTURE_FILTER_LINEAR
	_plate.auto_translate_mode = Node.AUTO_TRANSLATE_MODE_DISABLED
	_plate.text = race["name_plural"]
	_plate.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	_plate.vertical_alignment = VERTICAL_ALIGNMENT_CENTER
	_plate.add_theme_font_size_override("font_size", UiTheme.size("font_sign"))
	_plate.add_theme_color_override("font_color", UiTheme.color("ink"))
	add_child(_plate)
	toggled.connect(func(_on: bool) -> void: _show_state())
	mouse_entered.connect(_show_state)
	mouse_exited.connect(_show_state)
	_background = PortraitArt.backdrop(id)[0].lerp(PortraitArt.backdrop(id)[1], 0.35)


func _ready() -> void:
	_place()
	_show_state()


## The person of the chosen one, or of the one under the mouse, is alive.
func _show_state() -> void:
	_alive = button_pressed or is_hovered()
	var plate := StyleBoxFlat.new()
	plate.bg_color = UiTheme.color("gold" if button_pressed else "vellum")
	plate.border_color = UiTheme.color("ink")
	plate.border_width_top = 3
	plate.corner_radius_bottom_left = int(CORNER - BORDER)
	plate.corner_radius_bottom_right = int(CORNER - BORDER)
	_plate.add_theme_stylebox_override("normal", plate)
	queue_redraw()


func _process(delta: float) -> void:
	if _alive:
		_time += delta
		_person.queue_redraw()
	var wanted := LIFT if is_hovered() else 0.0
	if _raised != wanted:
		_raised = move_toward(_raised, wanted, delta * 40.0)
		_place()


func _place() -> void:
	_window.position = Vector2(0, -_raised)
	_window.size = SIZE
	_plate.position = Vector2(BORDER, SIZE.y - DROP - BORDER - PLATE - _raised)
	_plate.size = Vector2(SIZE.x - BORDER * 2.0, PLATE)
	queue_redraw()


func _draw() -> void:
	var card := Rect2(0, -_raised, SIZE.x, SIZE.y - DROP)
	var ink := UiTheme.color("ink")
	_arch(self, Rect2(0, DROP, SIZE.x, SIZE.y - DROP), ink)
	_arch(self, card, ink)
	_arch(self, card.grow(-BORDER), UiTheme.color("gold") if button_pressed else _background)
	if button_pressed:
		_arch(self, card.grow(-BORDER - FRAME), _background)


## Where the person is seen: the arch, down to the plate.
func _draw_window() -> void:
	var edge := BORDER + (FRAME if button_pressed else 0.0)
	_arch(_window, Rect2(edge, edge, SIZE.x - edge * 2.0, SIZE.y - DROP - BORDER - PLATE - edge + 1.0), Color.WHITE, false)


func _draw_person() -> void:
	_person.draw_rect(Rect2(Vector2.ZERO, SIZE), _background)
	var picture := _asleep if _alive and fmod(_time, 3.7) > 3.57 else _picture
	if picture == null:
		return
	var extent := picture.get_size() * (SIZE.x / CLOSER / picture.get_size().x) * Vector2(1.0, 1.0 + 0.005 * sin(_time * 1.8))
	_person.draw_texture_rect(picture, Rect2(Vector2((SIZE.x - extent.x) / 2.0, SIZE.y - DROP - BORDER - PLATE + 26.0 - extent.y), extent), false)


static func _arch(canvas: CanvasItem, rect: Rect2, fill: Color, bottom := true) -> void:
	var middle := roundf(rect.size.y * 0.6)
	canvas.draw_style_box(Ink.style(fill, rect.size.x / 2.0, 0, true, false), Rect2(rect.position, Vector2(rect.size.x, middle)))
	canvas.draw_style_box(Ink.style(fill, CORNER if bottom else 0.0, 0, false), Rect2(rect.position + Vector2(0, middle - 1.0), Vector2(rect.size.x, rect.size.y - middle + 1.0)))
