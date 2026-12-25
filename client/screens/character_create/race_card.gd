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
const FACE_SIDE := 68.0  # pixels of the face, see Puppet.face_area()
const FACE_AT := Vector2(49, 62)
## How each race is shown here, so that they are told apart at a glance.
const LOOKS := {"dwarf": {"hair_style": 1, "beard": 3, "hair_color": 1}, "elf": {"hair_style": 2, "hair_color": 2}, "gnome": {"hair_style": 3, "hair_color": 3},
	"orc": {"hair_style": 4, "hair_color": 4}, "troll": {"hair_style": 4, "hair_color": 5}, "undead": {"hair_style": 1, "beard": 1, "hair_color": 1}}

var puppet: CharacterPuppet
var _window := Control.new()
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
	puppet = CharacterPuppet.new()
	puppet.setup(int(race["race_id"]), LOOKS.get(race["code"], {}))
	puppet.process_mode = Node.PROCESS_MODE_DISABLED
	_window.add_child(puppet)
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
	_background = UiTheme.color("create_window_seal" if int(race["faction"]) == GameData.FACTION_SEAL else "create_window_veil")


func _ready() -> void:
	puppet.show_pose()  # facing us
	var face := puppet.face_area()
	puppet.scale = Vector2.ONE * FACE_SIDE / face.size.x
	puppet.position = FACE_AT - face.get_center() * puppet.scale
	_place()
	_show_state()


## The person of the chosen one, or of the one under the mouse, is alive.
func _show_state() -> void:
	puppet.process_mode = Node.PROCESS_MODE_INHERIT if button_pressed or is_hovered() else Node.PROCESS_MODE_DISABLED
	var plate := StyleBoxFlat.new()
	plate.bg_color = UiTheme.color("gold" if button_pressed else "vellum")
	plate.border_color = UiTheme.color("ink")
	plate.border_width_top = 3
	plate.corner_radius_bottom_left = int(CORNER - BORDER)
	plate.corner_radius_bottom_right = int(CORNER - BORDER)
	_plate.add_theme_stylebox_override("normal", plate)
	queue_redraw()


func _process(delta: float) -> void:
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


static func _arch(canvas: CanvasItem, rect: Rect2, fill: Color, bottom := true) -> void:
	var middle := roundf(rect.size.y * 0.6)
	canvas.draw_style_box(Ink.style(fill, rect.size.x / 2.0, 0, true, false), Rect2(rect.position, Vector2(rect.size.x, middle)))
	canvas.draw_style_box(Ink.style(fill, CORNER if bottom else 0.0, 0, false), Rect2(rect.position + Vector2(0, middle - 1.0), Vector2(rect.size.x, rect.size.y - middle + 1.0)))
