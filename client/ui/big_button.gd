class_name BigButton
extends Button
## The buttons that matter ("¡A las islas!", "¡Atacar!"): big, of one flat
## colour, and they sink when they are pressed. One that cannot be pressed
## looks like old parchment. As a toggle, the chosen one has a gold outline.

const SUNK := 0.8

var _fill: Color


## [param color_token]: the token of its colour (seal_wax, xp, tab_off…).
func _init(text_key: String, color_token: String, on_pressed: Callable, node_name: String = "") -> void:
	text = text_key
	if node_name != "":
		name = node_name
	focus_mode = Control.FOCUS_NONE  # Space must not press the last clicked button
	_fill = UiTheme.color(color_token)
	var ink := UiTheme.color("ink")
	add_theme_stylebox_override("normal", BigButtonStyle.new(_fill, ink))
	add_theme_stylebox_override("hover", BigButtonStyle.new(_fill.lightened(0.14), ink))
	for state in ["pressed", "hover_pressed"]:
		add_theme_stylebox_override(state, BigButtonStyle.new(_fill.lightened(0.06), ink, SUNK))
	add_theme_stylebox_override("disabled", BigButtonStyle.new(UiTheme.color("paper_slot"), ink, 0.0, true))
	add_theme_stylebox_override("focus", StyleBoxEmpty.new())
	add_theme_font_size_override("font_size", UiTheme.size("font_title"))
	for state in ["font_color", "font_hover_color", "font_pressed_color", "font_hover_pressed_color"]:
		add_theme_color_override(state, UiTheme.color("text"))
	add_theme_color_override("font_disabled_color", UiTheme.on_paper("text_dim"))
	add_theme_color_override("font_outline_color", ink)
	pressed.connect(on_pressed)
	_outline_for_state()


## The outline of the letters is only for the coloured ones: ink on parchment
## is read better alone.
func _outline_for_state() -> void:
	var wanted := 0 if disabled else UiTheme.size("text_outline")
	if get_theme_constant("outline_size") != wanted:
		add_theme_constant_override("outline_size", wanted)


## As a choice that stays: it keeps down, with a gold outline.
func as_choice() -> BigButton:
	toggle_mode = true
	var chosen: StyleBox = BigButtonStyle.new(_fill, UiTheme.color("gold"), SUNK)
	for state in ["pressed", "hover_pressed"]:
		add_theme_stylebox_override(state, chosen)
	return self


func _notification(what: int) -> void:
	if what == NOTIFICATION_DRAW:  # there is no signal for `disabled`
		_outline_for_state.call_deferred()
