class_name OptionsWindow
extends GameWindow
## Options (from the Esc menu): fullscreen, weather, sound and key bindings.
## Saved in user://settings.cfg and applied at once.

const ACTIONS: Array[String] = ["move_up", "move_down", "move_left", "move_right", "open_battle",
	"open_bags", "open_character", "open_map", "open_spellbook", "open_quest_log", "open_talents", "open_friends",
	"open_professions", "open_achievements", "open_group", "open_guild", "open_fame", "target_next", "toggle_debug_overlay", "open_staff"]

var _waiting_action := ""
var _key_buttons := {}
var _checks := {}  # key of the option -> its CheckBox

## An option of yes or no has changed.
signal toggled(option: String)


func _init() -> void:
	super("OPTIONS_TITLE", Vector2(320, 300))
	name = "OptionsWindow"


func _ready() -> void:
	super()
	_add_switch("OPTIONS_FULLSCREEN", "video", "fullscreen")
	_add_switch("OPTIONS_WEATHER", "video", "weather")
	_add_switch("OPTIONS_SCREEN_SHAKE", "video", "screen_shake")
	_add_switch("OPTIONS_HINTS", "ui", "hints")
	_add_switch("OPTIONS_SOUND", "audio", "enabled")
	for pair in [["OPTIONS_VOLUME_MASTER", "master"], ["OPTIONS_VOLUME_MUSIC", "music"], ["OPTIONS_VOLUME_SFX", "sfx"], ["OPTIONS_VOLUME_AMBIENCE", "ambience"]]:
		var row := UiKit.hbox()
		var l := UiKit.label(pair[0])
		l.custom_minimum_size = Vector2(120, 0)
		row.add_child(l)
		var slider := HSlider.new()
		slider.name = "Volume_" + pair[1]
		slider.min_value = 0.0
		slider.max_value = 1.0
		slider.step = 0.05
		slider.value = Settings.get_value("audio", pair[1])
		slider.size_flags_horizontal = Control.SIZE_EXPAND_FILL
		slider.value_changed.connect(func(v: float) -> void: _save_option("audio", pair[1], v))
		row.add_child(slider)
		body.add_child(row)
	var keys := GridContainer.new()
	keys.columns = 4
	for action in ACTIONS:
		keys.add_child(UiKit.label("KEY_" + action.to_upper()))
		var b := UiKit.dynamic_button(_key_name(action), _start_rebind.bind(action))
		_key_buttons[action] = b
		keys.add_child(b)
	body.add_child(keys)


func _add_switch(text_key: String, section: String, key: String) -> void:
	var box := CheckBox.new()
	box.name = "Switch_" + key
	box.text = text_key
	box.button_pressed = Settings.get_value(section, key)
	box.toggled.connect(func(on: bool) -> void:
		_save_option(section, key, on)
		toggled.emit(key))
	body.add_child(box)
	_checks[key] = box


## The hints can also be turned off from their own panel.
func _on_open() -> void:
	(_checks["hints"] as CheckBox).set_pressed_no_signal(Settings.get_value("ui", "hints"))


func _start_rebind(action: String) -> void:
	_waiting_action = action
	_key_buttons[action].text = tr("OPTIONS_PRESS_KEY")


func _input(event: InputEvent) -> void:
	if _waiting_action.is_empty() or not (event is InputEventKey) or not event.pressed:
		return
	get_viewport().set_input_as_handled()
	if event.physical_keycode != KEY_ESCAPE:
		Settings.set_value("keys", _waiting_action, event.physical_keycode)
		Settings.save()
		Game.apply_key_bindings()
	_key_buttons[_waiting_action].text = _key_name(_waiting_action)
	_waiting_action = ""


func _save_option(section: String, key: String, value: Variant) -> void:
	Settings.set_value(section, key, value)
	Settings.save()
	Game.apply_video_audio()


func _key_name(action: String) -> String:
	return UiKit.key_name(Settings.get_value("keys", action))
