class_name CharacterCard
extends BaseButton
## One of our characters in the list: its face looking out, its name, and its
## level and class. The chosen one is of gold; a deleted one is a ghost.

const SIZE := Vector2(280, 56)
const DROP := 4.0
const CORNER := 13.0
const FACE := Rect2(5, 5, 50, 42)
const PICTURE := 26.0

var character: Dictionary
var _puppet := CharacterPuppet.new()
var _window := Panel.new()
var _picture: Texture2D
var _name := UiKit.dynamic_label("Name")
var _what := UiKit.dynamic_label("What")
var _gone: bool


func _init(of: Dictionary, on_pressed: Callable) -> void:
	character = of
	name = "Char%d" % of["guid"]
	theme = UiTheme.paper()
	toggle_mode = true
	focus_mode = Control.FOCUS_NONE
	mouse_filter = Control.MOUSE_FILTER_PASS  # the wheel moves the list
	custom_minimum_size = SIZE
	texture_filter = CanvasItem.TEXTURE_FILTER_LINEAR_WITH_MIPMAPS
	_gone = of["purge_at"] > 0
	var klass := GameData.klass(of["class_id"])
	_picture = Ink.art("class_" + String(klass.get("code", "")))
	pressed.connect(on_pressed)
	var of_seal := GameData.faction_of(of["race_id"]) == GameData.FACTION_SEAL
	_window.add_theme_stylebox_override("panel", Ink.style(UiTheme.color("create_window_seal" if of_seal else "create_window_veil"), CORNER - 4.0))
	_window.clip_children = CanvasItem.CLIP_CHILDREN_AND_DRAW
	_window.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_window.position = FACE.position
	_window.size = FACE.size
	add_child(_window)
	_puppet.setup(int(of["race_id"]), of)
	_puppet.process_mode = Node.PROCESS_MODE_DISABLED
	_window.add_child(_puppet)
	_name.text = of["name"]
	_name.add_theme_font_size_override("font_size", UiTheme.size("font_sign"))
	_name.position = Vector2(66, 6)
	add_child(_name)
	_what.text = tr("CHAR_ROW_DELETED") if _gone else tr("CHAR_LEVEL_CLASS").format({"level": of["level"], "class": klass.get("name", "?")})
	_what.position = Vector2(66, 27)
	UiKit.color_text(_what, UiTheme.on_paper("text_dim"))
	add_child(_what)
	if _gone:
		_puppet.modulate = Color(1, 1, 1, 0.45)
		_picture = null
	toggled.connect(func(_on: bool) -> void: _show_state())
	mouse_entered.connect(_show_state)
	mouse_exited.connect(_show_state)


func _ready() -> void:
	_puppet.show_pose()  # facing us
	var face := _puppet.face_area()
	var zoom := FACE.size.y * 0.86 / face.size.y
	_puppet.scale = Vector2(zoom, zoom)
	_puppet.position = FACE.size / 2.0 + Vector2(0, 2) - face.get_center() * zoom


## The chosen one, or the one under the mouse, is alive.
func _show_state() -> void:
	_puppet.process_mode = Node.PROCESS_MODE_INHERIT if (button_pressed or is_hovered()) and not _gone else Node.PROCESS_MODE_DISABLED
	queue_redraw()


func _draw() -> void:
	var card := Rect2(0, 0, SIZE.x, SIZE.y - DROP)
	var fill := "gold" if button_pressed else "paper_slot" if _gone else "paper_field" if is_hovered() else "vellum"
	draw_style_box(Ink.style(UiTheme.color("ink"), CORNER), Rect2(card.position + Vector2(0, DROP), card.size))
	draw_style_box(Ink.style(UiTheme.color(fill), CORNER, 3), card)
	draw_style_box(Ink.style(UiTheme.color("ink"), CORNER - 2.0), FACE.grow(2.0))
	if _picture != null:
		draw_texture_rect(_picture, Rect2(Vector2(SIZE.x - PICTURE - 12.0, (card.size.y - PICTURE) / 2.0), Vector2.ONE * PICTURE), false)
