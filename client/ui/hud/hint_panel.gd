class_name HintPanel
extends PanelContainer
## The hint of the moment (Hints), over the action bar, with the button that
## turns all of them off.

const WIDTH := 300

var hints: Hints
var _text := UiKit.dynamic_label("Text")


func _init() -> void:
	name = "HintPanel"
	visible = false
	set_anchors_preset(Control.PRESET_CENTER_BOTTOM)
	grow_horizontal = Control.GROW_DIRECTION_BOTH
	grow_vertical = Control.GROW_DIRECTION_BEGIN
	offset_bottom = -146  # over the cast bar
	add_theme_stylebox_override("panel", UiTheme.window_style())
	var box := UiKit.vbox(4)
	add_child(box)
	_text.custom_minimum_size.x = WIDTH
	_text.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	_text.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	box.add_child(_text)
	var off := UiKit.button("HINT_TURN_OFF", func() -> void: hints.turn_off(), "TurnOff")
	off.size_flags_horizontal = Control.SIZE_SHRINK_CENTER
	box.add_child(off)


func setup(controller: Hints) -> void:
	hints = controller
	controller.changed.connect(_show)
	_show()


func _show() -> void:
	visible = hints.current != ""
	if not visible:
		return
	var keys: Array[String] = []
	for action in ["move_up", "move_left", "move_down", "move_right"]:
		keys.append(UiKit.key_name(Settings.get_value("keys", action)))
	_text.text = tr("HINT_" + hints.current.to_upper()).format({"keys": ", ".join(keys)})
