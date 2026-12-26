class_name PrivacyWindow
extends GameWindow
## What the others can know of us and the chat channels we are in. Each box
## shows what the server has kept, and cannot be touched while it would not listen.

const OPTIONS := [[PrivacyController.Option.APPEAR_OFFLINE, "PRIVACY_APPEAR_OFFLINE"], [PrivacyController.Option.HIDE_INGAME, "PRIVACY_HIDE_INGAME"],
	[PrivacyController.Option.HIDE_PUBLIC, "PRIVACY_HIDE_PUBLIC"], [PrivacyController.Option.CHRONICLE, "PRIVACY_CHRONICLE"]]
const TEXT_WIDTH := 400.0

var privacy: PrivacyController
var _boxes := {}  # Option -> CheckBox
var _channel_boxes := {}  # channel_id -> CheckBox


func _init() -> void:
	super("PRIVACY_TITLE", Vector2(430, 200))
	name = "PrivacyWindow"


func setup(controller: PrivacyController) -> void:
	privacy = controller
	controller.changed.connect(_refresh)


func _ready() -> void:
	super()
	for o: Array in OPTIONS:
		_boxes[o[0]] = _box("Privacy_%d" % o[0], o[1], func(on: bool) -> void: privacy.set_option(o[0], on))
		body.add_child(_boxes[o[0]])
		var hint := UiKit.label(o[1] + "_HINT")
		hint.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
		hint.custom_minimum_size.x = TEXT_WIDTH
		UiKit.color_text(hint, UiTheme.on_paper("text_dim"))
		body.add_child(hint)
	var heading := UiKit.label("PRIVACY_CHANNELS")
	UiTheme.style_title(heading)
	UiKit.color_text(heading, UiTheme.on_paper("title"))
	body.add_child(heading)
	var channels := GridContainer.new()
	channels.columns = 3
	channels.add_theme_constant_override("h_separation", 14)
	for id: int in PrivacyController.CHANNELS:
		_channel_boxes[id] = _box("Channel_%d" % id, ChatController.CHANNEL_NAMES[id], func(on: bool) -> void: privacy.set_channel(id, on))
		channels.add_child(_channel_boxes[id])
	body.add_child(channels)
	_refresh()


func _box(node_name: String, text_key: String, on_toggled: Callable) -> CheckBox:
	var box := CheckBox.new()
	box.name = node_name
	box.text = text_key
	box.focus_mode = Control.FOCUS_NONE
	box.toggled.connect(on_toggled)
	return box


func _on_open() -> void:
	_refresh()


func _refresh() -> void:
	if privacy == null:
		return  # built before entering the world
	for option: int in _boxes:
		var box: CheckBox = _boxes[option]
		box.set_pressed_no_signal(privacy.value(option) == 1)
		box.disabled = not privacy.can_change(option)
		box.tooltip_text = "PRIVACY_WAIT" if box.disabled and option != PrivacyController.Option.HIDE_PUBLIC else ""
	for id: int in _channel_boxes:
		var box: CheckBox = _channel_boxes[id]
		box.set_pressed_no_signal(privacy.channels.get(id, false))
