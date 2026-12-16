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
const MOCK_SERVER_SCRIPT := "res://dev/mock_server.gd"
const MOCK_AUTH_SCRIPT := "res://dev/auth_api_mock.gd"
const AUTO_PLAYER_SCRIPT := "res://dev/auto_player.gd"
const GROUP_PLAYER_SCRIPT := "res://dev/group_player.gd"

var args: LaunchArgs
## The authserver (HTTPS + JSON): login, realm list, ticket.
var auth: AuthApi
## Connection to the worldserver of the chosen realm, or null.
var world: Transport
## With --mock, the simulated server shared by both connections.
var mock_server: RefCounted
## What the screens share during a session (cleared when going back to login).
var session := {}
var debug_overlay: CanvasLayer
var _started_msec := 0
var _stopping := false
var _shots_taken: Array[String] = []
var _world_backlog: Array = []
## Extra lines for the F3 panel, filled by the world screen.
var debug_info := {}
## Keep-alive (01): the server closes idle sessions (900 s choosing a
## character, 120 s in the world), so a CMSG_PING goes every 30 s. Its answer
## gives the latency shown in the F3 panel.
const PING_SECONDS := 30.0
var ping_ms := -1
var _ping_sequence := 0
var _ping_sent_msec := {}
var _ping_elapsed := 0.0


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
	if args.use_mock and not ResourceLoader.exists(MOCK_SERVER_SCRIPT):
		# Release builds do not ship dev/: the simulated server is not there.
		Log.warn("client.bad_argument", {"problem": "--mock is only available in development builds"})
		args.use_mock = false
	get_tree().root.theme = UiTheme.build()  # the design tokens, for every screen
	apply_key_bindings()
	apply_video_audio()
	_apply_window_options()
	if args.quit_after_seconds > 0.0:
		get_tree().create_timer(args.quit_after_seconds).timeout.connect(quit.bind(0, "quit_after"))
	if ResourceLoader.exists(DEBUG_OVERLAY_SCENE):
		debug_overlay = load(DEBUG_OVERLAY_SCENE).instantiate()
		add_child(debug_overlay)
	if args.play_seconds > 0.0 and ResourceLoader.exists(AUTO_PLAYER_SCRIPT):
		_start_auto_player()


## --play: the game plays alone and leaves captures and a report.
func _start_auto_player() -> void:
	var in_group := args.play_mode == "group"
	var bot: Node = load(GROUP_PLAYER_SCRIPT if in_group else AUTO_PLAYER_SCRIPT).new()
	bot.name = "AutoPlayer"
	bot.seconds = args.play_seconds
	bot.out_directory = args.play_directory
	bot.account = args.play_account
	bot.password = args.autologin_password if args.autologin_password != "" else OS.get_environment(LaunchArgs.PASSWORD_ENV)
	bot.character = args.play_character
	bot.mode = args.play_mode
	if in_group:
		bot.role = args.play_role
		bot.sync_directory = args.play_sync
		bot.attack_by = args.play_attack
	add_child(bot)


func _process(_delta: float) -> void:
	# One place polls the connections; their signals reach the screens from here.
	if world != null:
		world.poll()
		_ping_elapsed += _delta
		if _ping_elapsed >= PING_SECONDS and world != null and world.is_open():
			_ping_elapsed = 0.0
			_ping_sequence += 1
			_ping_sent_msec[_ping_sequence] = Time.get_ticks_msec()
			world.send_fields(Opcodes.CMSG_PING, {"sequence": _ping_sequence})


func _notification(what: int) -> void:
	if what == NOTIFICATION_WM_CLOSE_REQUEST:
		quit(0, "window_closed")


## Changes the current screen (login, realm list, character select…).
func change_screen(scene_path: String) -> void:
	Log.info("ui.screen_changed", {"screen": scene_path.get_file().get_basename()})
	get_tree().change_scene_to_file.call_deferred(scene_path)


## The authserver client (simulated with --mock). Created once.
func auth_api() -> AuthApi:
	if auth == null:
		if args.use_mock:
			auth = load(MOCK_AUTH_SCRIPT).new(_mock())
		else:
			var http := AuthApiHttp.new(args.auth_url)
			http.log_event = Log.info
			auth = http
		auth.name = "AuthApi"
		add_child(auth)
	return auth


## Opens a new connection to the worldserver (closing the old one).
func open_world() -> Transport:
	close_world()
	world = _new_transport("world")
	return world


func _mock() -> RefCounted:
	if mock_server == null:
		mock_server = load(MOCK_SERVER_SCRIPT).new()
	return mock_server


func close_world() -> void:
	if world != null:
		world.close()
		world = null


## The connection is lost: the player is told, on any screen and also between
## two of them (the world takes a while to open). Until we have joined the
## realm, the realm list shows its own messages.
func _on_world_disconnected(reason: String) -> void:
	if reason != Transport.LOCAL_CLOSE and session.has("realm"):
		logout_with_notice("LOGIN_DISCONNECTED")


func _on_packet_for_ping(opcode: int, payload: PackedByteArray) -> void:
	if opcode != Opcodes.SMSG_PONG:
		return
	var fields: Variant = PacketCodec.read_fields(opcode, payload)
	if fields != null and _ping_sent_msec.has(fields["sequence"]):
		ping_ms = Time.get_ticks_msec() - _ping_sent_msec[fields["sequence"]]
		_ping_sent_msec.erase(fields["sequence"])


## Back to the login screen with a message (e.g. why the server closed the session).
func logout_with_notice(text_key: String) -> void:
	logout_to_login()
	session["notice"] = text_key


## Back to the login screen: closes everything and forgets the session.
func logout_to_login() -> void:
	close_world()
	if auth != null:
		auth.forget_session()
	session = {}
	change_screen("res://screens/login/login_screen.tscn")


## Keeps the world packets that arrive while the screen changes (right after
## SMSG_LOGIN_VERIFY_WORLD the server already sends chunks and entities).
func start_world_backlog() -> void:
	_world_backlog.clear()
	if world != null and not world.packet_received.is_connected(_keep_world_packet):
		world.packet_received.connect(_keep_world_packet)


## Returns the kept packets ([opcode, payload]) and stops keeping them.
func take_world_backlog() -> Array:
	if world != null and world.packet_received.is_connected(_keep_world_packet):
		world.packet_received.disconnect(_keep_world_packet)
	var packets := _world_backlog.duplicate()
	_world_backlog.clear()
	return packets


func _keep_world_packet(opcode: int, payload: PackedByteArray) -> void:
	_world_backlog.append([opcode, payload])


## Packets sent and received by both connections (for the F3 panel).
func packet_counts() -> Vector2i:
	var counts := Vector2i.ZERO
	if world != null:
		counts += Vector2i(world.packets_sent, world.packets_received)
	return counts


## The simulated transport with --mock, ENet + DTLS otherwise. Connect and
## disconnect events go to the log with the connection's name.
func _new_transport(label: String) -> Transport:
	var t: Transport
	if args.use_mock:
		t = load(MOCK_TRANSPORT_SCRIPT).new(_mock())
	else:
		var enet := TransportEnet.new()
		enet.log_event = Log.warn
		t = enet
	t.connected.connect(func() -> void: Log.info("net.connected", {"server": label, "mock": args.use_mock}))
	t.packet_received.connect(_on_packet_for_ping)
	t.disconnected.connect(func(reason: String) -> void:
		Log.info("net.disconnected", {"server": label, "reason": reason})
		_on_world_disconnected(reason))
	return t


## With --shots, saves a capture of the current screen as <name>.png.
## Returns false when not in shots mode or when there is nothing to capture
## (headless runs have no real viewport texture).
func take_shot(shot_name: String) -> bool:
	if args.shots_directory.is_empty() or _shots_taken.has(shot_name):
		return false
	_shots_taken.append(shot_name)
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
	close_world()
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


## Keys from the player's options (defaults are WoW-like). The arrows always
## move too. Called again when the player rebinds a key.
func apply_key_bindings() -> void:
	var extra := {"move_up": KEY_UP, "move_down": KEY_DOWN, "move_left": KEY_LEFT, "move_right": KEY_RIGHT}
	for action in SettingsStore.DEFAULTS["keys"]:
		if not InputMap.has_action(action):
			InputMap.add_action(action)
		InputMap.action_erase_events(action)
		for key in [Settings.get_value("keys", action), extra.get(action, 0)]:
			if key != 0:
				var event := InputEventKey.new()
				event.physical_keycode = key
				InputMap.action_add_event(action, event)


## Fullscreen and volumes from the player's options.
func apply_video_audio() -> void:
	if DisplayServer.get_name() != "headless":
		var mode := DisplayServer.WINDOW_MODE_FULLSCREEN if Settings.get_value("video", "fullscreen") else DisplayServer.WINDOW_MODE_WINDOWED
		if DisplayServer.window_get_mode() != mode:
			DisplayServer.window_set_mode(mode)
	for bus_name in ["Music", "SFX"]:
		if AudioServer.get_bus_index(bus_name) == -1:
			AudioServer.add_bus()
			AudioServer.set_bus_name(AudioServer.bus_count - 1, bus_name)
	for pair in [["Master", "master"], ["Music", "music"], ["SFX", "sfx"]]:
		var volume: float = Settings.get_value("audio", pair[1])
		AudioServer.set_bus_volume_db(AudioServer.get_bus_index(pair[0]), linear_to_db(maxf(volume, 0.0001)))
