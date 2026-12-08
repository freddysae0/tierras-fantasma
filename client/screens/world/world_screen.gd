extends Node2D
## In the world: the terrain and entities (WorldView), our character with
## prediction (LocalPlayer), a minimal HUD and the Esc menu. The full v0.1
## interface arrives in C5.

const SELECT := "res://screens/character_select/character_select.tscn"

var controller: WorldController
var view := WorldView.new()
var player: LocalPlayer
var player_view: EntityView
var my_guid := 0

var _dispatcher := PacketDispatcher.new()
var _tick_accumulator := 0.0
var _click_target: Variant = null
var _hud := CanvasLayer.new()
var _info: Label
var _status: Label
var _loading: Label
var _menu: VBoxContainer
var _ready_logged := false


func _ready() -> void:
	my_guid = int(Game.session.get("character", {}).get("guid", 0))
	view.name = "WorldView"
	add_child(view)
	_build_hud()
	controller = WorldController.new(Game.world)
	controller.log_event = Log.info
	controller.chunks_announced.connect(view.keep_only)
	controller.chunk_ready.connect(view.add_chunk)
	controller.object_created.connect(_on_object_created)
	controller.object_destroyed.connect(view.destroy_entity)
	controller.object_moved.connect(view.move_entity)
	controller.move_acknowledged.connect(_on_move_ack)
	_dispatcher.state = Opcodes.STATE_IN_WORLD
	_dispatcher.log_event = Log.info
	_dispatcher.register(Opcodes.SMSG_LOGOUT_RESPONSE, _on_logout_response)
	_dispatcher.register(Opcodes.SMSG_LOGOUT_COMPLETE, func(_f: Dictionary) -> void: Game.change_screen(SELECT))
	_dispatcher.register(Opcodes.SMSG_SESSION_CLOSED, func(_f: Dictionary) -> void: Game.logout_to_login())
	Game.world.packet_received.connect(_dispatcher.dispatch)
	Game.world.disconnected.connect(func(reason: String) -> void:
		if reason != Transport.LOCAL_CLOSE:
			Game.logout_to_login())
	controller.replay(Game.take_world_backlog())


func _on_object_created(fields: Dictionary) -> void:
	var local: bool = fields["guid"] == my_guid
	var entity := view.create_entity(fields, local)
	if local:
		player_view = entity
		player = LocalPlayer.new(Vector2(fields["x"], fields["y"]), fields["speed"], fields["facing"])
		player.is_walkable = view.is_walkable
		player.send = func(opcode: int, f: Dictionary, channel: int) -> void: Game.world.send_fields(opcode, f, channel)


func _on_move_ack(fields: Dictionary) -> void:
	if player == null:
		return
	player.acknowledge(fields["sequence"], Vector2(fields["x"], fields["y"]), fields["speed"])
	if player.last_correction > 0.5:
		Log.info("move.corrected", {"distance": snappedf(player.last_correction, 0.01), "pending": player.pending.size()})


func _process(delta: float) -> void:
	if player == null:
		return
	_tick_accumulator += delta
	while _tick_accumulator >= Movement.TICK_SECONDS:
		_tick_accumulator -= Movement.TICK_SECONDS
		player.tick(_input_direction())
	player_view.set_local_position(player.position, player.facing)
	_update_hud()


## Keyboard first; otherwise walk towards the clicked point until close.
func _input_direction() -> int:
	var v := Input.get_vector("move_left", "move_right", "move_up", "move_down")
	if v != Vector2.ZERO or _menu.visible:
		_click_target = null
		return 0 if _menu.visible else Movement.direction_from_vector(v)
	if _click_target != null:
		var to: Vector2 = _click_target - player.position
		if to.length() < 0.25:
			_click_target = null
			return 0
		return Movement.direction_from_vector(to)
	return 0


func _unhandled_input(event: InputEvent) -> void:
	if event.is_action_pressed("ui_cancel"):
		_menu.visible = not _menu.visible
		get_viewport().set_input_as_handled()
	elif event is InputEventMouseButton and event.pressed and event.button_index == MOUSE_BUTTON_LEFT and player != null:
		_click_target = view.get_global_mouse_position() / TerrainData.TILE_PIXELS


func _update_hud() -> void:
	var c: Dictionary = Game.session.get("character", {})
	_info.text = "%s · %s" % [c.get("name", "?"), tr("CHAR_ROW").format({"level": c.get("level", 1),
		"race": GameData.race(c.get("race_id", 1)).get("name", ""), "class": GameData.klass(c.get("class_id", 1)).get("name", "")})]
	var loading := not view.chunk_built_at(player.position)
	_loading.visible = loading
	var size := TerrainData.CHUNK_SIZE
	Game.debug_info = {
		"pos": "%.2f, %.2f" % [player.position.x, player.position.y],
		"chunk": "%d, %d" % [floori(player.position.x / size), floori(player.position.y / size)],
		"chunks": "%d (+%d)" % [view.chunks.size(), view.pending_chunks()],
		"entities": str(view.views.size()),
		"corrections": str(player.corrections),
		"build_ms": "%.2f" % view.last_build_ms,
	}
	if not loading and not _ready_logged:
		_ready_logged = true
		Log.info("world.ready", {"chunks": view.chunks.size(), "from_cache": controller.chunks_from_cache,
			"downloaded": controller.chunks_downloaded, "entities": view.views.size()})
		_after_ready()


func _after_ready() -> void:
	if await Game.take_shot("world"):
		Game.quit(0, "shots_done")


func _logout() -> void:
	Game.world.send_fields(Opcodes.CMSG_LOGOUT_REQUEST, {})


func _on_logout_response(fields: Dictionary) -> void:
	if fields["result"] != Opcodes.LogoutResult.LOGOUT_OK:
		UiKit.show_status(_status, "WORLD_LOGOUT_%s" % Opcodes.LogoutResult.find_key(fields["result"]), true)
	elif fields["instant"] == 0:
		UiKit.show_status(_status, "WORLD_LOGOUT_WAIT", false)


func _build_hud() -> void:
	_hud.name = "Hud"
	add_child(_hud)
	_info = UiKit.dynamic_label("Info")
	_info.position = Vector2(8, 6)
	_hud.add_child(_info)
	_status = UiKit.label("", "Status")
	_status.position = Vector2(8, 24)
	_hud.add_child(_status)
	_loading = UiKit.label("WORLD_LOADING", "Loading")
	_loading.set_anchors_preset(Control.PRESET_CENTER)
	_loading.position = Vector2(440, 260)
	_hud.add_child(_loading)
	_menu = UiKit.vbox(6)
	_menu.name = "Menu"
	_menu.visible = false
	_menu.position = Vector2(400, 200)
	_menu.add_child(UiKit.button("WORLD_LOGOUT", _logout, "Logout"))
	_menu.add_child(UiKit.button("WORLD_QUIT", func() -> void: Game.quit(0, "menu_quit"), "Quit"))
	_menu.add_child(UiKit.button("WORLD_RESUME", func() -> void: _menu.visible = false, "Resume"))
	_hud.add_child(_menu)
