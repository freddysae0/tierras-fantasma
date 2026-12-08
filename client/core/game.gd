extends Node
## Autoload "Game": global client state and screen changes.
## Reads the launch options, installs the texts, applies --mute,
## --window-position and --quit-after, and owns the F3 debug overlay.

const CLIENT_VERSION := "0.0.1"
const LOCALE := "es"
const DEBUG_OVERLAY_SCENE := "res://ui/debug_overlay.tscn"
## Only loaded with --mock, by path: dev/ is not exported, so the release
## build must never reference it by class name.
const MOCK_TRANSPORT_SCRIPT := "res://dev/transport_mock.gd"

var args: LaunchArgs
## The connection in use (authserver for now), or null.
var transport: Transport
var debug_overlay: CanvasLayer
var _started_msec := 0
var _stopping := false


func _ready() -> void:
	_started_msec = Time.get_ticks_msec()
	args = LaunchArgs.from_os()
	if not I18n.install(LOCALE):
		Log.error("client.error", {"what": "i18n_missing", "locale": LOCALE})
	Log.info("client.started", {
		"version": CLIENT_VERSION,
		"godot": Engine.get_version_info()["string"],
		"os": OS.get_name(),
		"headless": DisplayServer.get_name() == "headless",
		"mock": args.use_mock,
	})
	for problem in args.errors:
		Log.warn("client.bad_argument", {"problem": problem})
	_apply_window_options()
	if args.quit_after_seconds > 0.0:
		get_tree().create_timer(args.quit_after_seconds).timeout.connect(quit.bind(0, "quit_after"))
	if ResourceLoader.exists(DEBUG_OVERLAY_SCENE):
		debug_overlay = load(DEBUG_OVERLAY_SCENE).instantiate()
		add_child(debug_overlay)


func _process(_delta: float) -> void:
	# One place polls the connection; its signals reach the screens from here.
	if transport != null:
		transport.poll()


func _notification(what: int) -> void:
	if what == NOTIFICATION_WM_CLOSE_REQUEST:
		quit(0, "window_closed")


## Changes the current screen (login, realm list, character select…).
func change_screen(scene_path: String) -> void:
	Log.info("ui.screen_changed", {"screen": scene_path.get_file().get_basename()})
	get_tree().change_scene_to_file.call_deferred(scene_path)


## Creates the connection: the simulated one with --mock, ENet + DTLS otherwise.
## Its connect and disconnect events go to the log.
func open_transport() -> Transport:
	close_transport()
	if args.use_mock:
		transport = load(MOCK_TRANSPORT_SCRIPT).new()
	else:
		var enet := TransportEnet.new(TLSOptions.client())
		enet.log_event = Log.warn
		transport = enet
	transport.connected.connect(func() -> void: Log.info("net.connected", {"mock": args.use_mock}))
	transport.disconnected.connect(func(reason: String) -> void: Log.info("net.disconnected", {"reason": reason}))
	return transport


func close_transport() -> void:
	if transport != null:
		transport.close()
		transport = null


## With --shots, saves a capture of the current screen as <name>.png.
## Returns false when not in shots mode or when there is nothing to capture
## (headless runs have no real viewport texture).
func take_shot(shot_name: String) -> bool:
	if args.shots_directory.is_empty():
		return false
	if DisplayServer.get_name() == "headless":
		Log.warn("client.shot_skipped", {"shot": shot_name, "why": "headless"})
		return false
	await RenderingServer.frame_post_draw
	var path := args.shots_directory.path_join(shot_name + ".png")
	var err := get_viewport().get_texture().get_image().save_png(path)
	Log.info("client.shot_saved", {"shot": shot_name, "ok": err == OK})
	return err == OK


## Logs client.stopped and closes the game.
func quit(exit_code: int = 0, reason: String = "") -> void:
	if _stopping:
		return
	_stopping = true
	close_transport()
	Log.info("client.stopped", {
		"exit_code": exit_code,
		"reason": reason,
		"uptime_ms": Time.get_ticks_msec() - _started_msec,
	})
	get_tree().quit(exit_code)


func _apply_window_options() -> void:
	if args.mute:
		AudioServer.set_bus_mute(AudioServer.get_bus_index("Master"), true)
	if args.has_window_position and DisplayServer.get_name() != "headless":
		DisplayServer.window_set_position(args.window_position)
