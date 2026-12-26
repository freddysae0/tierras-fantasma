class_name UiKit
extends RefCounted
## Small helpers to build the provisional screens in code until the design
## system (C5) exists. Texts are i18n keys; Godot translates them.

const FACTION_COLORS := {1: Color("8cc0ff"), 2: Color("ff8c72")}  # same as tokens faction_seal / faction_veil


static func label(text_key: String, node_name: String = "") -> Label:
	var l := Label.new()
	l.text = text_key
	if node_name != "":
		l.name = node_name
	return l


## A dark box behind a label that has no window: the world has names too.
static func backed(l: Label) -> Label:
	var s := UiTheme.window_style()
	s.set_border_width_all(0)
	s.set_content_margin_all(1)
	s.content_margin_left = UiTheme.size("padding")
	s.content_margin_right = UiTheme.size("padding")
	l.add_theme_stylebox_override("normal", s)
	return l


## A label that is read over anything: with the ink outline of the drawings.
static func inked(l: Label) -> Label:
	l.add_theme_constant_override("outline_size", UiTheme.size("text_outline"))
	l.add_theme_color_override("font_outline_color", UiTheme.color("ink"))
	return l


## A label whose text is built in code with tr(): automatic translation off.
static func dynamic_label(node_name: String = "") -> Label:
	var l := Label.new()
	l.auto_translate_mode = Node.AUTO_TRANSLATE_MODE_DISABLED
	if node_name != "":
		l.name = node_name
	return l


## A text that fits in [param width] pixels on one line, ending in "…" if it was longer.
static func shortened(text: String, font: Font, width: float, font_size: int = UiTheme.size("font")) -> String:
	if font.get_string_size(text, HORIZONTAL_ALIGNMENT_LEFT, -1, font_size).x <= width:
		return text
	while text != "" and font.get_string_size(text + "…", HORIZONTAL_ALIGNMENT_LEFT, -1, font_size).x > width:
		text = text.left(-1)
	return text.strip_edges() + "…"


## A number with decimals for the player: in Spanish they go after a comma.
static func decimal(value: float, digits: int) -> String:
	return String.num(value, digits).pad_decimals(digits).replace(".", ",")


static func button(text_key: String, on_pressed: Callable, node_name: String = "") -> Button:
	var b := Button.new()
	b.text = text_key
	b.focus_mode = Control.FOCUS_NONE  # Space must not press the last clicked button
	b.pressed.connect(on_pressed)
	if node_name != "":
		b.name = node_name
	return b


## A button whose text is built in code (names, numbers): no translation.
static func dynamic_button(text: String, on_pressed: Callable) -> Button:
	var b := Button.new()
	b.auto_translate_mode = Node.AUTO_TRANSLATE_MODE_DISABLED
	b.text = text
	b.focus_mode = Control.FOCUS_NONE
	b.pressed.connect(on_pressed)
	return b


## Name of a key for the player: the special ones are translated (KEYNAME_*).
static func key_name(keycode: int) -> String:
	var english := OS.get_keycode_string(keycode)
	var text_key := "KEYNAME_" + english.to_upper().replace(" ", "_")
	var translated := String(TranslationServer.translate(text_key))
	return english if translated == text_key else translated


## A question with two buttons; it removes itself when it closes.
static func question(title_key: String, text: String, ok_key: String = "COMMON_ACCEPT", cancel_key: String = "COMMON_CANCEL") -> ConfirmationDialog:
	var dialog := ConfirmationDialog.new()
	UiTheme.dress_dialog(dialog)
	dialog.title = title_key
	dialog.dialog_text = text
	dialog.ok_button_text = ok_key
	dialog.cancel_button_text = cancel_key
	dialog.visibility_changed.connect(func() -> void: if not dialog.visible: dialog.queue_free())
	return dialog


## Something long to read, with a button to close it; it removes itself then.
static func reading(title_key: String) -> AcceptDialog:
	var dialog := AcceptDialog.new()
	UiTheme.dress_dialog(dialog)
	dialog.title = title_key
	dialog.ok_button_text = "COMMON_CLOSE"
	var text := RichTextLabel.new()
	text.name = "Text"
	text.custom_minimum_size = Vector2(560, 360)
	dialog.add_child(text)
	dialog.visibility_changed.connect(func() -> void: if not dialog.visible: dialog.queue_free())
	return dialog


## Empties what is going to be built again. The old nodes leave at once: until
## they are freed they would keep their names, and the new ones would lose theirs.
static func empty(containers: Array) -> void:
	for container: Node in containers:
		for child in container.get_children():
			container.remove_child(child)
			child.queue_free()


## The colour of the letters alone: `modulate` would also paint the coins and
## the icons inside the text.
static func color_text(control: Control, color: Color) -> void:
	for state in (["font_color"] if control is Label else ["font_color", "font_hover_color", "font_pressed_color", "font_hover_pressed_color"]):
		control.add_theme_color_override(state, color)


static func vbox(separation: int = 6) -> VBoxContainer:
	var box := VBoxContainer.new()
	box.add_theme_constant_override("separation", separation)
	return box


static func hbox(separation: int = 6) -> HBoxContainer:
	var box := HBoxContainer.new()
	box.add_theme_constant_override("separation", separation)
	return box


## Shows a status message (an i18n key) in the colour of the text or in the one of the errors.
static func show_status(status: Label, text_key: String, is_error: bool) -> void:
	status.text = text_key
	if is_error:  # its colour depends on what it is written on
		status.add_theme_color_override("font_color", status.get_theme_color("error_color", "Label"))
	else:
		status.remove_theme_color_override("font_color")


## Enter (main or keypad), pressed now. Not "ui_accept": that one includes Space.
static func is_enter(event: InputEvent) -> bool:
	return event is InputEventKey and event.pressed and not event.echo 		and (event.keycode == KEY_ENTER or event.keycode == KEY_KP_ENTER)


static func full_rect(control: Control) -> Control:
	control.set_anchors_preset(Control.PRESET_FULL_RECT)
	return control
