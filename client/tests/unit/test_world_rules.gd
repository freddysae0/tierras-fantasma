extends GutTest
## Q1 and Q3: the client shows what the server says (calidad-del-juego.md,
## S15 to S18, S20 and S21).

const WorldSession := preload("res://tests/support/world_session.gd")
const MockServer := preload("res://dev/mock_server.gd")
const DEER := 77  # a template the simulated server does not know

var session: RefCounted
var screen: Node


func before_each() -> void:
	session = WorldSession.new(self)
	screen = await session.start()


func after_each() -> void:
	session.stop()


func _frames(count: int = 3) -> void:
	for i in count:
		await get_tree().process_frame


# --- S15: the provisional figure ------------------------------------------------------

## Takes the questions and does not answer them, to choose when the answer comes.
class SilentServer extends Transport:
	func send(_opcode: int, _payload: PackedByteArray, _channel: int = CHANNEL_RELIABLE) -> void:
		pass


func _see_creature(template_id: int) -> EntityView:
	screen.creatures.world = SilentServer.new()
	session.receive(Opcodes.SMSG_OBJECT_CREATE, WorldSession.creature(900, template_id, 33.0, 33.0))
	await _frames()
	return screen.view.views[900]


func _answer(template_id: int, found: int, sprite_key: String) -> void:
	var t: Dictionary = MockServer.new()._creature_template(template_id)
	t.merge({"entry": template_id, "found": found, "name": "Ciervo", "sprite_key": sprite_key}, true)
	session.receive(Opcodes.SMSG_CREATURE_QUERY_RESPONSE, t)
	await _frames()


func test_nothing_is_drawn_until_the_template_arrives() -> void:
	var mob: EntityView = await _see_creature(DEER)
	assert_null((mob._preview as Puppet)._mesh, "nothing, not even a provisional figure")
	await _answer(DEER, 1, "creature/wolf_grey")
	assert_true(mob.has_art(), "its art")


func test_the_provisional_figure_is_for_creatures_without_art() -> void:
	var mob: EntityView = await _see_creature(DEER)
	await _answer(DEER, 1, "creature/no_such_art")
	assert_true((mob._preview as Puppet).provisional)


func test_the_provisional_figure_is_also_for_unknown_templates() -> void:
	var mob: EntityView = await _see_creature(DEER)
	await _answer(DEER, 0, "")
	assert_true((mob._preview as Puppet).provisional)


func test_a_creature_seen_before_is_drawn_at_once() -> void:
	await _see_creature(DEER)
	await _answer(DEER, 1, "creature/wolf_grey")
	session.receive(Opcodes.SMSG_OBJECT_CREATE, WorldSession.creature(901, DEER, 34.0, 33.0))
	await _frames()
	assert_true(screen.view.views[901].has_art())


# --- S16: ghost ---------------------------------------------------------------------------

func test_releasing_the_spirit_takes_us_to_the_graveyard() -> void:
	session.receive(Opcodes.SMSG_PLAYER_DIED, {"killer_guid": 0, "killer_type": 0, "durability_lost_pct": 0, "auto_release_in_ms": 60000})
	session.receive(Opcodes.SMSG_DEATH_RELEASE_LOC, {"map_id": screen.view.map_id, "x": 40.0, "y": 20.0})
	assert_eq(screen.player.position, Vector2(40, 20))
	assert_eq(screen.player.drawn_position(), Vector2(40, 20), "and the camera with us")
	assert_eq(screen.player_view.tile_position(), Vector2(40, 20))
	assert_eq(screen.player.pending.size(), 0)
	assert_eq(screen.death.state, DeathController.State.GHOST)
	screen.player_view._process(0.5)
	assert_lt(screen.player_view._clip.self_modulate.a, 1.0, "translucent")


func test_entering_as_a_ghost_shows_the_ghost_window() -> void:
	session.leave()
	Game.start_world_backlog()
	Game.world.send_fields(Opcodes.CMSG_PLAYER_LOGIN, {"guid": 1})
	Game.world.poll()
	session.receive(Opcodes.SMSG_CORPSE_LOCATION, {"map_id": 1, "x": 60.0, "y": 60.0, "reclaim_in_ms": 0})
	screen = load(WorldSession.WORLD).instantiate()
	session.screen = screen
	add_child(screen)
	await _frames()
	assert_eq(screen.death.state, DeathController.State.GHOST)
	var panel: Control = screen.hud.get_node("DeathPanel")
	assert_true(panel.visible)
	assert_eq(screen.hud._death_text.text, tr("DEATH_GHOST"))
	assert_false(screen.hud._release.visible)
	screen.player_view._process(0.5)
	assert_lt(screen.player_view._clip.self_modulate.a, 1.0, "our character is drawn as a ghost")


func test_dead_is_darker_and_alive_has_its_colours() -> void:
	screen.death._change_state(DeathController.State.DEAD)
	assert_eq(screen.player_view._preview.modulate, EntityView.DEAD_TINT)
	screen.death._change_state(DeathController.State.ALIVE)
	assert_eq(screen.player_view._preview.modulate, Color.WHITE)


# --- S17 and S20: experience and level ---------------------------------------------------

func _xp_gained(total: int) -> void:
	session.receive(Opcodes.SMSG_XP_GAINED, {"amount": 60, "source": 0, "source_ref": 0, "rest_bonus": 0, "racial_bonus": 0,
		"group_bonus": 0, "xp": total, "rest_xp": 25})


func _xp_state(level: int, xp: int) -> void:
	session.receive(Opcodes.SMSG_XP_STATE, {"level": level, "max_level": 60, "xp": xp, "xp_to_next": 900, "rest_xp": 0, "rest_state": 0})


func test_the_bar_moves_with_each_experience_gain() -> void:
	_xp_state(1, 0)
	_xp_gained(60)
	_xp_gained(120)
	await _frames()
	assert_eq(screen.units.xp, 120)
	assert_eq(screen.units.rest_xp, 25)
	assert_true(screen.hud.xp_bar._label.text.contains("120 / 900"), screen.hud.xp_bar._label.text)


func test_levelling_up_changes_the_frame_and_the_character_window() -> void:
	_xp_state(1, 0)
	screen.hud.character_window.open()
	session.receive(Opcodes.SMSG_LEVELUP_VISUAL, {"guid": 1, "new_level": 2})
	_xp_state(2, 10)
	await _frames()
	assert_eq(screen.units.unit(1)["level"], 2, "what the frame draws")
	assert_true(screen.hud.character_window._header.text.contains("Nivel 2"), screen.hud.character_window._header.text)
	assert_true(screen.hud.xp_bar._label.text.contains("Nivel 2"))


func test_another_player_levelling_up_changes_its_frame() -> void:
	session.receive(Opcodes.SMSG_OBJECT_CREATE, WorldSession.creature(902, 0, 33.0, 33.0))
	session.receive(Opcodes.SMSG_LEVELUP_VISUAL, {"guid": 902, "new_level": 9})
	assert_eq(screen.units.unit(902)["level"], 9)


# --- S18: leaving the world ----------------------------------------------------------------

func test_leaving_the_world_leaves_nothing_listening() -> void:
	var left := []
	for property in ["controller", "units", "chat", "battle", "inventory", "combat", "creatures", "death", "loot", "gossip",
			"spells", "quests", "economy", "support", "player"]:
		assert_not_null(screen.get(property), property)
		left.append([property, weakref(screen.get(property))])
	var listening := Game.world.packet_received.get_connections().size()
	session.leave()
	screen = null
	await _frames()
	for entry in left:
		assert_null(entry[1].get_ref(), "%s is still in memory" % entry[0])
	assert_lt(Game.world.packet_received.get_connections().size(), listening - 14)
	session.receive(Opcodes.SMSG_CHUNK_AVAILABLE, {"map_id": 1, "chunks": [{"cx": 0, "cy": 0, "version": 1}]})
	screen = await session.enter()
	assert_eq(Game.world.packet_received.get_connections().size(), listening, "the same when entering again")


func test_leaving_before_our_character_arrives_frees_the_camera() -> void:
	var view := WorldView.new()
	add_child(view)
	var camera := view.camera
	view.free()
	assert_false(is_instance_valid(camera))


## Reading pictures in a task of WorkerThreadPool leaves an object of the
## engine behind for each one (Godot 4.7.2). The world goes on meanwhile and has
## things of its own that come and go: what is left behind grows every time.
func test_preparing_the_terrain_leaves_nothing_in_memory() -> void:
	var chunk := {"cx": 0, "cy": 0, "corners": screen.view.chunks.values()[0].corners, "objects": [], "decal_seed": 5}
	var alive: Array[float] = []
	for i in 6:
		var art := TerrainArt.new()
		art.in_background = true
		var plan := art.plan_chunk(chunk)
		while not plan.ready:
			await get_tree().process_frame
			art.collect()
		plan = null
		art = null
		await _frames()
		alive.append(Performance.get_monitor(Performance.OBJECT_COUNT))
	var grown := range(2, alive.size()).map(func(i: int) -> float: return alive[i] - alive[i - 1])
	assert_lte(grown.min(), 0.0, "objects more each time: %s" % [grown])


## Closing the connection (leaving the game, a session closed by the server)
## leaves the screen alive for one frame more.
func test_walking_while_the_connection_closes_is_not_an_error() -> void:
	Input.action_press("move_right")
	screen._process(0.1)
	Game.close_world()
	screen._process(0.1)
	screen.hud.character_window.open()
	Input.action_release("move_right")
	assert_gt(screen.player.sequence, 1, "it was walking")


# --- S21: the pass to the realm ----------------------------------------------------------------

class UnsteadyAuth extends AuthApi:
	var replies: Array = []
	var asked := 0

	func realm_ticket(_realm_id: int) -> Dictionary:
		asked += 1
		await get_tree().process_frame
		return replies.pop_front()


const LOST := {"status": 0, "body": {}}


func _choose_realm(replies: Array, times: int = 1) -> Dictionary:
	var api := UnsteadyAuth.new()
	add_child_autofree(api)
	api.replies = replies
	var shown: Array = []
	var opened := [0]
	var controller := RealmListController.new(api, func() -> Transport:
		opened[0] += 1
		return SilentServer.new())
	controller.status_changed.connect(func(key: String, is_error: bool) -> void: shown.append([key, is_error]))
	for i in times:
		await controller.choose({"id": 1})
	return {"asked": api.asked, "opened": opened[0], "shown": shown}


func test_a_lost_pass_is_asked_for_again() -> void:
	var ok := {"status": 200, "body": {"result": "TICKET_OK", "ticket": "00ff", "address": "127.0.0.1", "port": 7}}
	var result := await _choose_realm([LOST, ok])
	assert_eq(result["asked"], 2)
	assert_eq(result["opened"], 1)


func test_a_pass_lost_twice_shows_the_message() -> void:
	var result := await _choose_realm([LOST, LOST, LOST])
	assert_eq(result["asked"], 2, "only once more")
	assert_eq(result["shown"].back(), ["REALM_CONNECTION_FAILED", true])


func test_an_answer_from_the_server_is_not_asked_again() -> void:
	var result := await _choose_realm([{"status": 200, "body": {"result": "TICKET_REALM_OFFLINE"}}])
	assert_eq(result["asked"], 1)
	assert_eq(result["shown"].back(), ["REALM_OFFLINE", true])


func test_never_more_than_three_passes_per_minute() -> void:
	var result := await _choose_realm([LOST, LOST, LOST, LOST, LOST, LOST, LOST, LOST], 4)
	assert_eq(result["asked"], 3)
	assert_eq(result["shown"].back(), ["REALM_RATE_LIMITED", true])
