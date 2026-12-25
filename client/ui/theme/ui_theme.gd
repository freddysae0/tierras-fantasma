class_name UiTheme
extends RefCounted
## Reads the design tokens (ui/theme/tokens.json) and builds the Godot Theme
## for every screen. Frames ask UiTheme for colours and sizes by name.

const TOKENS_PATH := "res://ui/theme/tokens.json"
const FONT_PATH := "res://assets/font/Baloo2.ttf"
## The three coins, as characters that go inside any text (tools/art/gen_font_coins.py).
const COINS_FONT_PATH := "res://assets/font/Coins.ttf"
const TITLE_FONT_PATH := "res://assets/font/GrenzeGotisch.ttf"
## How bold each font is, and what is taken off over and under its lines: both
## come with a lot of air, for the accents of other scripts.
const FONT_LOOK := {FONT_PATH: {"weight": 700, "top": -3, "bottom": -2}, TITLE_FONT_PATH: {"weight": 800, "top": -4, "bottom": -2}}

const DIALOG_TITLE := 34  # height of the title of a dialog

static var _tokens := {}
static var _paper: Theme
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


## The font for titles, or null without art.
static func title_font() -> Font:
	return _font(TITLE_FONT_PATH)


## One of our fonts, or null without art. What they do not have ("↑"…) is
## drawn with the engine's font.
static func _font(path: String) -> Font:
	if not _fonts.has(path):
		if not ResourceLoader.exists(path):
			return null
		var font := FontVariation.new()
		font.base_font = load(path)
		font.variation_opentype = {TextServerManager.get_primary_interface().name_to_tag("wght"): FONT_LOOK[path]["weight"]}
		font.spacing_top = FONT_LOOK[path]["top"]
		font.spacing_bottom = FONT_LOOK[path]["bottom"]
		font.fallbacks = [load(COINS_FONT_PATH), _fallback(font, size("font" if path == FONT_PATH else "font_title"))]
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


## The same colour, dark enough to be read on the vellum of the windows.
static func on_paper(token: String) -> Color:
	return color("paper_" + token) if tokens()["color"].has("paper_" + token) else color(token)


## A sheet of vellum with the thick outline and the hard shadow of the drawings.
static func paper_style() -> StyleBoxFlat:
	var s := StyleBoxFlat.new()
	s.bg_color = color("vellum")
	s.border_color = color("ink")
	s.set_border_width_all(size("paper_border"))
	s.set_corner_radius_all(size("paper_radius"))
	s.set_content_margin_all(size("paper_padding"))
	s.shadow_color = color("ink")
	s.shadow_size = 1
	s.shadow_offset = Vector2(0, size("paper_drop"))
	return s


## What changes on vellum: the letters are ink, and the fields to write are light.
static func paper() -> Theme:
	if _paper == null:
		_paper = build()
		_paper.set_color("font_color", "Label", color("ink"))
		_paper.set_color("error_color", "Label", on_paper("error"))
		for state in ["font_color", "font_hover_color", "font_pressed_color", "font_hover_pressed_color"]:
			_paper.set_color(state, "CheckBox", color("ink"))
		for state in ["up_icon_modulate", "up_hover_icon_modulate", "up_pressed_icon_modulate", "down_icon_modulate", "down_hover_icon_modulate", "down_pressed_icon_modulate"]:
			_paper.set_color(state, "SpinBox", color("ink"))
		for state in ["normal", "hover", "pressed", "hover_pressed", "disabled"]:
			_paper.set_stylebox(state, "CheckBox", StyleBoxEmpty.new())
		_paper.set_color("default_color", "RichTextLabel", color("ink"))
		_paper.set_stylebox("panel", "AcceptDialog", _inside_a_dialog())
		_paper.set_constant("title_height", "Window", DIALOG_TITLE)
		_paper.set_color("title_color", "Window", color("paper_title"))
		_paper.set_constant("title_outline_size", "Window", 0)
		for state in ["embedded_border", "embedded_unfocused_border"]:
			var frame := paper_style()
			frame.set_expand_margin_all(size("paper_border"))
			frame.expand_margin_top = DIALOG_TITLE
			_paper.set_stylebox(state, "Window", frame)
		for type in ["LineEdit", "TextEdit"]:
			_paper.set_color("font_color", type, color("ink"))
			_paper.set_color("caret_color", type, color("ink"))
			_paper.set_color("font_uneditable_color", type, on_paper("text_dim"))
			_paper.set_color("font_readonly_color", type, on_paper("text_dim"))
			_paper.set_color("font_placeholder_color", type, on_paper("text_dim"))
		for state in ["normal", "focus", "read_only"]:
			var s := StyleBoxFlat.new()
			s.bg_color = color("paper_field")
			s.border_color = color("gold" if state == "focus" else "ink")
			s.set_border_width_all(size("border"))
			s.set_corner_radius_all(size("radius"))
			s.set_content_margin_all(size("padding"))
			_paper.set_stylebox(state, "LineEdit", s)
			_paper.set_stylebox(state, "TextEdit", s)
	return _paper


## The sheet inside a dialog: its outline is the one of its window.
static func _inside_a_dialog() -> StyleBoxFlat:
	var s := StyleBoxFlat.new()
	s.bg_color = color("vellum")
	s.set_content_margin_all(size("paper_padding"))
	return s


## A dialog as a sheet of vellum. It closes with its buttons or with Esc: the
## cross of the engine does not fit in the frame.
static func dress_dialog(dialog: AcceptDialog) -> void:
	dialog.theme = paper()
	dialog.add_theme_font_override("title_font", title_font())
	dialog.add_theme_font_size_override("title_font_size", size("font_title"))
	for state in ["close", "close_pressed"]:
		dialog.add_theme_icon_override(state, ImageTexture.create_from_image(Image.create_empty(1, 1, false, Image.FORMAT_RGBA8)))


## Windows hide what is under them, so their text can be read.
static func window_style() -> StyleBoxFlat:
	var s := panel_style()
	s.bg_color = color("window")
	return s


static func build() -> Theme:
	var theme := Theme.new()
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
	theme.set_color("error_color", "Label", color("error"))
	_style_tabs(theme)
	_style_scroll(theme)
	_style_switches(theme)
	var tag := paper_style()
	tag.set_content_margin_all(size("padding") + 2)
	tag.set_corner_radius_all(size("radius"))
	tag.shadow_offset.y = 3
	theme.set_stylebox("panel", "TooltipPanel", tag)
	theme.set_color("font_color", "TooltipLabel", color("ink"))
	theme.set_color("font_shadow_color", "TooltipLabel", Color.TRANSPARENT)
	return theme


## The boxes to tick and the volumes.
static func _style_switches(theme: Theme) -> void:
	for state in ["checked", "checked_disabled"]:
		theme.set_icon(state, "CheckBox", Ink.art("check_on"))
	for state in ["unchecked", "unchecked_disabled"]:
		theme.set_icon(state, "CheckBox", Ink.art("check_off"))
	for state in ["grabber", "grabber_highlight", "grabber_disabled"]:
		theme.set_icon(state, "HSlider", Ink.art("slider"))
	for state in ["slider", "grabber_area", "grabber_area_highlight"]:
		var s := StyleBoxFlat.new()
		s.bg_color = color("paper_slot" if state == "slider" else "xp")
		s.border_color = color("ink")
		s.set_border_width_all(size("border"))
		s.set_corner_radius_all(4)
		s.content_margin_top = 4
		s.content_margin_bottom = 4
		theme.set_stylebox(state, "HSlider", s)


## A thin thumb of ink, on nothing.
static func _style_scroll(theme: Theme) -> void:
	for state in ["scroll", "scroll_focus", "grabber", "grabber_highlight", "grabber_pressed"]:
		var s := StyleBoxFlat.new()
		var thumb: bool = state.begins_with("grabber")
		s.bg_color = color("button" if state == "grabber" else "button_hover") if thumb else Color(color("ink"), 0.18)
		s.set_corner_radius_all(4)
		s.set_border_width_all(1 if thumb else 0)
		s.border_color = color("ink")
		s.content_margin_left = 4
		s.content_margin_right = 4
		theme.set_stylebox(state, "VScrollBar", s)


## Tabs as the ones of a book: the open one is vellum.
static func _style_tabs(theme: Theme) -> void:
	for state in ["tab_selected", "tab_unselected", "tab_hovered", "tab_disabled", "tab_focus"]:
		var s := StyleBoxFlat.new()
		s.bg_color = color("vellum" if state == "tab_selected" else "tab_off")
		s.draw_center = state != "tab_focus"
		s.border_color = color("ink")
		s.set_border_width_all(0 if state == "tab_focus" else size("border"))
		s.border_width_bottom = 0
		s.corner_radius_top_left = size("radius")
		s.corner_radius_top_right = size("radius")
		s.content_margin_left = 8
		s.content_margin_right = 8
		s.content_margin_top = 2
		s.content_margin_bottom = 2
		theme.set_stylebox(state, "TabBar", s)
	theme.set_color("font_selected_color", "TabBar", color("ink"))
	theme.set_color("font_unselected_color", "TabBar", color("text"))
	theme.set_color("font_hovered_color", "TabBar", color("text"))
