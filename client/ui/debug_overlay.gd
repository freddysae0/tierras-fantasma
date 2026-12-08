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
	_label = Label.new()
	_label.position = Vector2(4, 4)
	_label.auto_translate_mode = Node.AUTO_TRANSLATE_MODE_DISABLED  # built with tr() below
	add_child(_label)


func _unhandled_input(event: InputEvent) -> void:
	if event.is_action_pressed("toggle_debug_overlay"):
		visible = not visible
		get_viewport().set_input_as_handled()


func _process(delta: float) -> void:
	_elapsed += delta
	if not visible or _elapsed < REFRESH_SECONDS:
		return
	var transport: Transport = Game.transport
	var sent := transport.packets_sent if transport != null else 0
	var received := transport.packets_received if transport != null else 0
	_label.text = "%s %d\n%s —\n%s ↑%.0f ↓%.0f" % [
		tr("DEBUG_FPS"), Engine.get_frames_per_second(),
		tr("DEBUG_PING"),
		tr("DEBUG_PACKETS"), (sent - _last_sent) / _elapsed, (received - _last_received) / _elapsed,
	]
	_last_sent = sent
	_last_received = received
	_elapsed = 0.0
