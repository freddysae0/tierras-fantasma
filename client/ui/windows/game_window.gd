class_name GameWindow
extends PanelContainer
## Base of the movable in-game windows (Breach, character, options…): a title
## bar you can drag, a close button, and the position remembered while the
## game runs.

static var _positions := {}

var title_key := ""
var body := UiKit.vbox(UiTheme.size("gap"))
var _dragging := false


func _init(window_title_key: String, min_size: Vector2) -> void:
	title_key = window_title_key
	custom_minimum_size = min_size
	visible = false


func _ready() -> void:
	var box := UiKit.vbox(UiTheme.size("gap"))
	add_child(box)
	var bar := UiKit.hbox()
	var title := UiKit.label(title_key, "Title")
	title.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	title.modulate = UiTheme.color("gold")
	UiTheme.style_title(title)
	title.mouse_filter = Control.MOUSE_FILTER_PASS
	bar.add_child(title)
	bar.add_child(UiKit.dynamic_button("x", close))
	bar.gui_input.connect(_on_bar_input)
	box.add_child(bar)
	box.add_child(body)
	if _positions.has(name):
		position = _positions[name]


func toggle() -> void:
	if visible:
		close()
	else:
		open()


func open() -> void:
	visible = true
	move_to_front()
	if not _positions.has(name):
		position = (get_viewport_rect().size - get_combined_minimum_size()) / 2
	_on_open()


func close() -> void:
	visible = false


## A click anywhere on the window brings it to the front (as in WoW).
func _gui_input(event: InputEvent) -> void:
	if event is InputEventMouseButton and event.pressed:
		move_to_front()


## Override to refresh the contents when the window opens.
func _on_open() -> void:
	pass


func _on_bar_input(event: InputEvent) -> void:
	if event is InputEventMouseButton and event.button_index == MOUSE_BUTTON_LEFT:
		_dragging = event.pressed
	elif event is InputEventMouseMotion and _dragging:
		position += event.relative
		_positions[name] = position
