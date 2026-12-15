class_name UiTheme
extends RefCounted
## Reads the design tokens (ui/theme/tokens.json) and builds the Godot Theme
## for every screen. Frames ask UiTheme for colours and sizes by name.

const TOKENS_PATH := "res://ui/theme/tokens.json"
const FONT_PATH := "res://assets/font/font_small.fnt"
const TITLE_FONT_PATH := "res://assets/font/font_large.fnt"

static var _tokens := {}
static var _fonts := {}  # path -> Font


static func tokens() -> Dictionary:
	if _tokens.is_empty():
		_tokens = JSON.parse_string(FileAccess.get_file_as_string(TOKENS_PATH))
	return _tokens


static func color(token: String) -> Color:
	return Color(tokens()["color"][token])


static func size(token: String) -> int:
	return int(tokens()["size"][token])


static func faction_color(faction: int) -> Color:
	match faction:
		1: return color("faction_seal")
		2: return color("faction_veil")
	return color("neutral")


## power_type as the server sends it (03): 0 none, 1 mana, 2 rage, 3 energy, 4 focus.
static func power_color(power_type: int) -> Color:
	return color(["power_bg", "power_mana", "power_rage", "power_energy", "power_focus"][clampi(power_type, 0, 4)])


## The 16 px bitmap font for titles, or null without art.
static func title_font() -> Font:
	return _font(TITLE_FONT_PATH)


## One of our bitmap fonts, or null without art. They only have the letters of
## Spanish: the rest ("·", "ö", "↑"…) is drawn with the engine's font.
static func _font(path: String) -> Font:
	if not _fonts.has(path):
		if not ResourceLoader.exists(path):
			return null
		var font := FontVariation.new()
		font.base_font = load(path)
		font.fallbacks = [_fallback(font.base_font, size("font" if path == FONT_PATH else "font_title"))]
		_fonts[path] = font
	return _fonts[path]


static func style_title(label: Label) -> void:
	var font := title_font()
	if font != null:
		label.add_theme_font_override("font", font)
	label.add_theme_font_size_override("font_size", size("font_title"))


static func panel_style(border_token: String = "panel_border") -> StyleBoxFlat:
	var s := StyleBoxFlat.new()
	s.bg_color = color("panel")
	s.border_color = color(border_token)
	s.set_border_width_all(size("border"))
	s.set_corner_radius_all(size("radius"))
	s.set_content_margin_all(size("padding"))
	return s


## The engine's font with the line height of ours: without it, every line
## would be as tall as the engine's font needs, even with no letter of it.
static func _fallback(ours: Font, font_size: int) -> Font:
	var engine_font := ThemeDB.fallback_font as FontFile
	if engine_font == null:
		return ThemeDB.fallback_font
	var font: FontFile = engine_font.duplicate()
	font.set_cache_ascent(0, font_size, ours.get_ascent(font_size))
	font.set_cache_descent(0, font_size, ours.get_descent(font_size))
	return font


## Windows hide what is under them, so their text can be read.
static func window_style() -> StyleBoxFlat:
	var s := panel_style()
	s.bg_color = color("window")
	return s


static func build() -> Theme:
	var theme := Theme.new()
	# The bitmap font drawn for the game (ui.font_small, 12 px line height).
	theme.default_font = _font(FONT_PATH)
	theme.default_font_size = size("font")
	theme.set_color("font_color", "Label", color("text"))
	theme.set_color("font_color", "Button", color("text"))
	theme.set_color("font_hover_color", "Button", color("text"))
	theme.set_color("font_pressed_color", "Button", color("gold"))
	theme.set_color("font_disabled_color", "Button", color("text_disabled"))
	theme.set_color("font_color", "LineEdit", color("text"))
	theme.set_color("font_placeholder_color", "LineEdit", color("text_dim"))
	theme.set_color("font_color", "CheckBox", color("text"))
	theme.set_stylebox("panel", "PanelContainer", panel_style())
	theme.set_stylebox("panel", "Panel", panel_style())
	theme.set_stylebox("panel", "AcceptDialog", window_style())
	theme.set_stylebox("panel", "PopupMenu", window_style())
	for state in ["normal", "hover", "pressed", "disabled", "focus"]:
		var s := StyleBoxFlat.new()
		var token: String = {"normal": "button", "hover": "button_hover", "pressed": "button_pressed",
			"disabled": "button_disabled", "focus": "button_hover"}[state]
		s.bg_color = color(token)
		s.border_color = color("panel_border_light" if state == "focus" else "panel_border")
		s.set_border_width_all(size("border"))
		s.set_corner_radius_all(size("radius"))
		s.content_margin_left = size("padding") * 2
		s.content_margin_right = size("padding") * 2
		s.content_margin_top = size("padding") - 1
		s.content_margin_bottom = size("padding") - 1
		theme.set_stylebox(state, "Button", s)
	var edit := StyleBoxFlat.new()
	edit.bg_color = Color(0, 0, 0, 0.45)
	edit.border_color = color("panel_border")
	edit.set_border_width_all(size("border"))
	edit.set_content_margin_all(size("padding"))
	theme.set_stylebox("normal", "LineEdit", edit)
	var focus := edit.duplicate()
	focus.border_color = color("panel_border_light")
	theme.set_stylebox("focus", "LineEdit", focus)
	return theme
