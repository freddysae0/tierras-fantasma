class_name GameWindow
extends PanelContainer
## Base of the movable in-game windows (Breach, character, options…): a sheet
## of vellum with a title bar you can drag, a seal that closes it, and the
## position remembered while the game runs. A window is as big as its contents, up to the size of the
## screen: from there on, the contents scroll.

## Free space kept between a window and the edge of the screen.
const SCREEN_MARGIN := 8.0
## What the chat and the action bar take at the bottom: a window that fits
## above them does not cover them.
const BOTTOM_HUD := 142.0

static var _positions := {}

var title_key := ""
var body := UiKit.vbox(UiTheme.size("gap"))
## What is always in sight, under the part that scrolls. Hidden until it is used.
var footer := UiKit.vbox(UiTheme.size("gap"))
## The contents scroll from this height on, even with room left on the screen.
var body_limit := INF
var _bar := UiKit.hbox()
var _scroll := ScrollContainer.new()
var _dragging := false
var _fit_pending := false


func _init(window_title_key: String, min_size: Vector2) -> void:
	title_key = window_title_key
	custom_minimum_size = min_size
	visible = false
	theme = UiTheme.paper()
	add_theme_stylebox_override("panel", UiTheme.paper_style())


func _ready() -> void:
	var box := UiKit.vbox(UiTheme.size("gap"))
	add_child(box)
	var title := UiKit.label(title_key, "Title")
	title.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	UiKit.color_text(title, UiTheme.on_paper("title"))
	UiTheme.style_title(title)
	title.mouse_filter = Control.MOUSE_FILTER_PASS
	_bar.add_child(title)
	_bar.add_child(SealButton.new(close))
	_bar.gui_input.connect(_on_bar_input)
	box.add_child(_bar)
	_scroll.size_flags_vertical = Control.SIZE_EXPAND_FILL
	_scroll.horizontal_scroll_mode = ScrollContainer.SCROLL_MODE_DISABLED
	box.add_child(_scroll)
	body.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	body.size_flags_vertical = Control.SIZE_EXPAND_FILL
	_scroll.add_child(body)
	body.minimum_size_changed.connect(_ask_fit)
	footer.visible = false
	box.add_child(footer)
	footer.minimum_size_changed.connect(_ask_fit)
	footer.visibility_changed.connect(_ask_fit)


func toggle() -> void:
	if visible:
		close()
	else:
		open()


func open() -> void:
	visible = true
	move_to_front()
	_on_open()
	_ask_fit()


func close() -> void:
	visible = false


## A click anywhere on the window brings it to the front (as in WoW).
func _gui_input(event: InputEvent) -> void:
	if event is InputEventMouseButton and event.pressed:
		move_to_front()


## Override to refresh the contents when the window opens.
func _on_open() -> void:
	pass


## Once per frame at most: lists are rebuilt child by child.
func _ask_fit() -> void:
	if visible and not _fit_pending:
		_fit_pending = true
		_fit.call_deferred()


## Takes the size of the contents, without going over the screen, and goes to
## the centre (or where the player left it).
func _fit() -> void:
	_fit_pending = false
	if not is_inside_tree():
		return
	var screen := get_viewport_rect().size
	var wanted := body.get_combined_minimum_size()
	var around := _bar.get_combined_minimum_size().y + UiTheme.size("gap") + get_theme_stylebox("panel").get_minimum_size().y
	if footer.visible:
		around += footer.get_combined_minimum_size().y + UiTheme.size("gap")
	_scroll.custom_minimum_size.y = minf(minf(wanted.y, body_limit), screen.y - SCREEN_MARGIN * 2 - around)
	reset_size()
	if _positions.has(name):
		position = _positions[name]
	else:
		position = ((screen - size) / 2).round()
		position.y = maxf(minf(position.y, screen.y - BOTTOM_HUD - size.y), minf(position.y, SCREEN_MARGIN))
	_keep_on_screen()


func _keep_on_screen() -> void:
	position = position.clamp(Vector2.ZERO, (get_viewport_rect().size - size).max(Vector2.ZERO))


func _on_bar_input(event: InputEvent) -> void:
	if event is InputEventMouseButton and event.button_index == MOUSE_BUTTON_LEFT:
		_dragging = event.pressed
	elif event is InputEventMouseMotion and _dragging:
		position += event.relative
		_keep_on_screen()
		_positions[name] = position
