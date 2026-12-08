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


## A label whose text is built in code with tr(): automatic translation off.
static func dynamic_label(node_name: String = "") -> Label:
	var l := Label.new()
	l.auto_translate_mode = Node.AUTO_TRANSLATE_MODE_DISABLED
	if node_name != "":
		l.name = node_name
	return l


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


static func vbox(separation: int = 6) -> VBoxContainer:
	var box := VBoxContainer.new()
	box.add_theme_constant_override("separation", separation)
	return box


static func hbox(separation: int = 6) -> HBoxContainer:
	var box := HBoxContainer.new()
	box.add_theme_constant_override("separation", separation)
	return box


## Shows a status message (an i18n key) in white or in the error colour.
static func show_status(status: Label, text_key: String, is_error: bool) -> void:
	status.text = text_key
	status.modulate = UiTheme.color("error") if is_error else Color.WHITE


## Enter (main or keypad), pressed now. Not "ui_accept": that one includes Space.
static func is_enter(event: InputEvent) -> bool:
	return event is InputEventKey and event.pressed and not event.echo 		and (event.keycode == KEY_ENTER or event.keycode == KEY_KP_ENTER)


static func full_rect(control: Control) -> Control:
	control.set_anchors_preset(Control.PRESET_FULL_RECT)
	return control
