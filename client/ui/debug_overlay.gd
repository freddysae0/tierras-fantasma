extends CanvasLayer
## F3 debug panel: FPS and packets per second in each direction. Ping, tile,
## chunk and entities arrive with the world (C3) and movement (C4).

const REFRESH_SECONDS := 0.5

var _label: Label
var _elapsed := 0.0
var _last_sent := 0
var _last_received := 0


func _ready() -> void:
	layer = 100
	visible = false
	var panel := PanelContainer.new()
	panel.position = Vector2(6, 104)  # under the unit frames, over the chat
	panel.mouse_filter = Control.MOUSE_FILTER_IGNORE
	panel.theme = get_tree().root.theme  # it does not go through a CanvasLayer
	add_child(panel)
	_label = Label.new()
	_label.auto_translate_mode = Node.AUTO_TRANSLATE_MODE_DISABLED  # built with tr() below
	panel.add_child(_label)


func _unhandled_input(event: InputEvent) -> void:
	if event.is_action_pressed("toggle_debug_overlay"):
		visible = not visible
		get_viewport().set_input_as_handled()


func _process(delta: float) -> void:
	_elapsed += delta
	if not visible or _elapsed < REFRESH_SECONDS:
		return
	var counts := Game.packet_counts()
	var sent := counts.x
	var received := counts.y
	_label.text = "%s %d\n%s %s\n%s %.0f / %.0f" % [
		tr("DEBUG_FPS"), Engine.get_frames_per_second(),
		tr("DEBUG_PING"), ("%d ms" % Game.ping_ms) if Game.ping_ms >= 0 else "—",
		tr("DEBUG_PACKETS"), (sent - _last_sent) / _elapsed, (received - _last_received) / _elapsed,
	]
	_label.text += "\n%s %.0f · %s ms" % [tr("DEBUG_PUPPETS"), Puppet.drawn / _elapsed, UiKit.decimal(Puppet.spent_usec / 1000.0 / _elapsed / maxf(1.0, Engine.get_frames_per_second()), 2)]
	Puppet.drawn = 0
	Puppet.spent_usec = 0
	for key in Game.debug_info:
		_label.text += "\n%s %s" % [tr("DEBUG_" + key.to_upper()), Game.debug_info[key]]
	_last_sent = sent
	_last_received = received
	_elapsed = 0.0
