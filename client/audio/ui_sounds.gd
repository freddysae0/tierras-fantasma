class_name UiSounds
extends Node
## The sounds of the interface: any button, box, slider, tab and window of the
## game, without each one having to know about it.

## What a button does may sound by itself (a window, a race, a thing): if it
## does within these seconds, its click is not heard. One gesture, one sound.
const SAME_GESTURE := 0.1
const WINDOW_SOUNDS := ["ui_open", "ui_close"]

var _sfx: SfxPlayer


func _init(sfx: SfxPlayer) -> void:
	name = "UiSounds"
	_sfx = sfx


func _enter_tree() -> void:
	get_tree().node_added.connect(_on_node_added)


func _exit_tree() -> void:
	get_tree().node_added.disconnect(_on_node_added)


func _on_node_added(node: Node) -> void:
	if node is BaseButton:
		_listen(node.pressed, _on_pressed.bind(node))
		if node is BigButton:  # only the ones that matter: a sack of slots would not stop
			_listen(node.mouse_entered, _on_hover.bind(node))
	elif node is Slider:
		_listen(node.value_changed, _on_slide)
	elif node is TabBar:
		_listen(node.tab_clicked, _on_tab)
	elif node is PopupMenu:
		_listen(node.index_pressed, _on_chosen)
	elif node is GameWindow:
		_listen(node.visibility_changed, _on_window.bind(node))


## A node that leaves the tree and comes back is added again.
func _listen(what: Signal, how: Callable) -> void:
	if not what.is_connected(how):
		what.connect(how)


func _on_pressed(button: BaseButton) -> void:
	var is_choice := button.toggle_mode and not button is BigButton
	_click("ui_check" if button is CheckBox else ("ui_tab" if is_choice else "ui_click"))


func _on_chosen(_index: int) -> void:
	_click("ui_click")


func _on_tab(_index: int) -> void:
	_sfx.play("ui_tab")


func _on_slide(_value: float) -> void:
	_sfx.play("ui_slider")


func _on_hover(button: BigButton) -> void:
	if not button.disabled:
		_sfx.play("ui_hover")


## Later in the frame, when what the button does has been done.
func _click(sound: String) -> void:
	_click_if_silent.call_deferred(sound, _sfx.now.call())


func _click_if_silent(sound: String, at: float) -> void:
	for v in _sfx.interface_voices:
		if v.id != 0 and v.sound != "ui_hover" and absf(v.started - at) < SAME_GESTURE:
			return
	_sfx.play(sound)


## The windows with a sound of their own are in sounds.json: [open, close].
func _on_window(window: GameWindow) -> void:
	if not window.is_inside_tree():
		return
	var sounds: Array = SoundBank.rules()["windows"].get(String(window.get_script().get_global_name()), WINDOW_SOUNDS)
	var sound: String = sounds[0 if window.visible else 1]
	if sound != "":
		_sfx.play(sound)
