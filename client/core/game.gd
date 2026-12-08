extends Node
## Autoload "Game": global client state and screen changes.
## Reads the launch options, installs the texts, applies --mute,
## --window-position and --quit-after, and owns the F3 debug overlay.

const CLIENT_VERSION := "0.0.1"
const LOCALE := "es"
const DEBUG_OVERLAY_SCENE := "res://ui/debug_overlay.tscn"

var args: LaunchArgs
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
		add_child(load(DEBUG_OVERLAY_SCENE).instantiate())


func _notification(what: int) -> void:
	if what == NOTIFICATION_WM_CLOSE_REQUEST:
		quit(0, "window_closed")


## Changes the current screen (login, realm list, character select…).
func change_screen(scene_path: String) -> void:
	Log.info("ui.screen_changed", {"screen": scene_path.get_file().get_basename()})
	get_tree().change_scene_to_file.call_deferred(scene_path)


## Logs client.stopped and closes the game.
func quit(exit_code: int = 0, reason: String = "") -> void:
	if _stopping:
		return
	_stopping = true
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
