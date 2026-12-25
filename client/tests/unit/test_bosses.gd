extends GutTest
## T5, points 5 and 6: warned areas, boss frame, dungeons and the loading
## screen (juego-completo.md, S7).

const WorldSession := preload("res://tests/support/world_session.gd")
const BOSS := 2000002

var session: RefCounted
var screen: Node
var hud: Hud
var ground: GroundZones


func before_each() -> void:
	get_tree().root.size = Vector2i(960, 540)
	session = WorldSession.new(self)
	screen = await session.start()
	hud = screen.hud
	ground = screen.systems.ground


func after_each() -> void:
	session.stop()


func _zone(id: int, shape: int, style: int, size_a: float, size_b: float = 0.0, angle: float = 0.0, tiles: Array = [], active_ms: int = 0) -> GroundZoneView:
	session.receive(Opcodes.SMSG_GROUND_ZONE, {"zone_id": id, "caster_guid": BOSS, "spell_id": 0, "shape": shape, "style": style, "x": 30.0, "y": 30.0,
		"size_a": size_a, "size_b": size_b, "angle": angle, "warn_ms": 2000, "active_ms": active_ms, "tiles": tiles})
	return ground.zones.get(id)


func _box(zone: GroundZoneView, part: float = 1.0) -> Rect2:
	var loop: PackedVector2Array = zone.loops(part)[0]
	var box := Rect2(loop[0], Vector2.ZERO)
	for p in loop:
		box = box.expand(p)
	return Rect2(box.position / 32.0, box.size / 32.0)


func _encounter(state: int, phase: int = 1) -> void:
	session.receive(Opcodes.SMSG_ENCOUNTER, {"boss_guid": BOSS, "template_id": 2, "state": state, "phase": phase, "elapsed_ms": 65000})


# --- areas ------------------------------------------------------------------------

func test_each_shape_covers_what_the_server_says() -> void:
	var circle := _box(_zone(1, Opcodes.GroundShape.GROUND_CIRCLE, 0, 3.0))
	assert_almost_eq(circle.size.x, 6.0, 0.05)
	var line := _box(_zone(2, Opcodes.GroundShape.GROUND_LINE, 0, 8.0, 2.0, 0.0))
	assert_almost_eq(line.position.x, 0.0, 0.05, "from the boss, to the east")
	assert_almost_eq(line.size, Vector2(8, 2), Vector2(0.05, 0.05))
	var south := _box(_zone(3, Opcodes.GroundShape.GROUND_CONE, 0, 5.0, 1.0, PI / 2.0))
	assert_almost_eq(south.end.y, 5.0, 0.05, "the angle grows towards the south")
	assert_almost_eq(south.position.y, 0.0, 0.05)
	var ring := _zone(4, Opcodes.GroundShape.GROUND_RING, 0, 6.0, 4.0)
	assert_eq(ring.loops(1.0).size(), 2, "with its hole")
	assert_almost_eq(_box(ring).size.x, 12.0, 0.05)
	var tiles := _zone(5, Opcodes.GroundShape.GROUND_TILES, 0, 0.0, 0.0, 0.0, [{"x": 30, "y": 30}, {"x": 31, "y": 30}])
	assert_eq(tiles.loops(1.0).size(), 2)
	assert_true(_box(tiles).is_equal_approx(Rect2(0, 0, 1, 1)), str(_box(tiles)))


func test_the_warning_fills_and_then_it_hits_and_goes() -> void:
	var zone := _zone(1, Opcodes.GroundShape.GROUND_CIRCLE, 0, 3.0)
	zone._process(1.0)
	assert_almost_eq(zone.progress(), 0.5, 0.02)
	assert_false(zone.is_active())
	assert_almost_eq(_box(zone, zone.progress()).size.x, 3.0, 0.2, "half full")
	zone._process(1.05)
	assert_true(zone.is_active())
	zone._process(1.0)
	await get_tree().process_frame
	assert_false(ground.zones.has(1), "one hit and it is over")


func test_a_burning_ground_stays_until_its_time_or_until_it_is_removed() -> void:
	var zone := _zone(1, Opcodes.GroundShape.GROUND_CIRCLE, Opcodes.GroundStyle.GROUND_FIRE, 3.0, 0.0, 0.0, [], 5000)
	zone._process(4.0)
	assert_true(zone.is_active() and not zone.is_over())
	session.receive(Opcodes.SMSG_GROUND_ZONE_REMOVED, {"zone_id": 1})
	assert_false(ground.zones.has(1))
	zone = _zone(2, Opcodes.GroundShape.GROUND_CIRCLE, Opcodes.GroundStyle.GROUND_WATER, 3.0, 0.0, 0.0, [], 3600000)
	zone._process(600.0)
	assert_false(zone.is_over(), "the ones of the whole fight wait for the server")


func test_danger_and_safety_differ_without_the_colour() -> void:
	var danger := _zone(1, Opcodes.GroundShape.GROUND_CIRCLE, Opcodes.GroundStyle.GROUND_POISON, 3.0)
	var safe := _zone(2, Opcodes.GroundShape.GROUND_CIRCLE, Opcodes.GroundStyle.GROUND_SAFE, 3.0)
	assert_false(danger._stripes.is_empty(), "stripes")
	assert_true(safe._stripes.is_empty())
	assert_true(safe.is_safe() and not danger.is_safe())
	for style in Opcodes.GroundStyle.values():
		assert_true(GroundZoneView.TOKENS.has(style), str(style))


func test_every_style_and_shape_can_be_drawn() -> void:
	var id := 10
	for shape in Opcodes.GroundShape.values():
		for style in Opcodes.GroundStyle.values():
			_zone(id, shape, style, 4.0, 1.0, 0.7, [{"x": 30, "y": 31}], 1000)
			id += 1
	await get_tree().process_frame
	await get_tree().process_frame
	assert_eq(ground.zones.size(), Opcodes.GroundShape.size() * Opcodes.GroundStyle.size())
	assert_lt(ground.get_index(), screen.view.entities.get_index(), "under who stands there")


# --- boss -------------------------------------------------------------------------

func test_the_boss_has_its_frame_with_health_phase_and_cast() -> void:
	watch_signals(screen.systems.encounter)
	var frame := hud.extras.boss_frame
	assert_false(frame.visible)
	session.receive(Opcodes.SMSG_OBJECT_CREATE, WorldSession.creature(BOSS, 2, 34.5, 32.5))
	session.receive(Opcodes.SMSG_UNIT_HEALTH, {"guid": BOSS, "health": 250, "max_health": 1000, "power_type": 0, "power": 0, "max_power": 0, "secondary_power": 0})
	_encounter(Opcodes.EncounterState.ENCOUNTER_START)
	assert_true(frame.visible)
	assert_almost_eq(frame.health_ratio(), 0.25, 0.001)
	assert_eq(frame._health.text, "25 %")
	assert_eq(frame._phase.text, "Fase 1 · 1:05")
	session.receive(Opcodes.SMSG_SPELL_START, {"caster_guid": BOSS, "cast_id": 4, "spell_id": 1001, "target_guid": 1, "cast_time_ms": 2000})
	frame._show()
	assert_true(frame._cast.visible)
	_encounter(Opcodes.EncounterState.ENCOUNTER_PHASE, 2)
	assert_true(frame._phase.text.begins_with("Fase 2"))
	_encounter(Opcodes.EncounterState.ENCOUNTER_WON)
	assert_false(frame.visible)
	assert_signal_emit_count(screen.systems.encounter, "started", 1)
	assert_signal_emitted_with_parameters(screen.systems.encounter, "phase_changed", [2])
	assert_signal_emitted_with_parameters(screen.systems.encounter, "boss_defeated", [BOSS, 2])


func test_what_the_boss_says_comes_out_big_and_what_others_say_does_not() -> void:
	_encounter(Opcodes.EncounterState.ENCOUNTER_START)
	var line := {"message_id": 5, "chat_type": Opcodes.ChatMsgType.CHAT_MSG_YELL, "channel_id": 0, "sender_guid": 77, "sender_name": "Tello", "sender_flags": 0, "language_garbled": 0, "text": "¡Vamos!"}
	session.receive(Opcodes.SMSG_MESSAGECHAT, line)
	assert_ne(hud.extras.announcer.current().get("title", ""), "¡Vamos!")
	line["sender_guid"] = BOSS
	line["text"] = "¡La marea sube!"
	session.receive(Opcodes.SMSG_MESSAGECHAT, line)
	assert_eq(hud.extras.announcer.current()["title"], "¡La marea sube!")
	_encounter(Opcodes.EncounterState.ENCOUNTER_WON)
	assert_eq(hud.extras.announcer.current()["title"], "¡La marea sube!", "his last words are not cut")
	assert_true(hud.extras.announcer._waiting.any(func(w: Dictionary) -> bool: return w["kind"] == "victory"))


func test_the_frames_of_a_fight_do_not_cover_each_other() -> void:
	session.receive(Opcodes.SMSG_OBJECT_CREATE, WorldSession.creature(BOSS, 2, 34.5, 32.5))
	screen._set_target(BOSS)
	_encounter(Opcodes.EncounterState.ENCOUNTER_START)
	Game.world.send_fields(Opcodes.CMSG_GROUP_INVITE, {"name": "Bruma"})
	Game.world.poll()
	for i in 3:
		await get_tree().process_frame
	var shown: Array[Control] = [hud.player_frame, hud.target_frame, hud.extras.boss_frame, hud.extras.party_frames, hud.minimap, hud.chat_frame, hud.errors, hud.extras.announcer]
	for i in shown.size():
		for j in range(i + 1, shown.size()):
			assert_false(shown[i].get_global_rect().intersects(shown[j].get_global_rect()), "%s %s and %s %s" % [shown[i].name, shown[i].get_global_rect(), shown[j].name, shown[j].get_global_rect()])


# --- dungeons ---------------------------------------------------------------------

func _offer(killed: int = 0) -> void:
	session.receive(Opcodes.SMSG_DUNGEON_OFFER, {"dungeon_id": 1, "name": "Cripta de la Marea", "description": "Suena una campana.", "min_level": 8, "max_level": 12,
		"players_inside": 0, "bosses_killed": killed, "bosses_total": 2})


func test_the_entrance_offers_the_dungeon_and_leaving_it_takes_the_offer_away() -> void:
	var window := hud.extras.dungeon_window
	_offer()
	assert_true(window.visible)
	assert_true(window._enter.visible and not window._leave.visible and not window._reset.visible)
	assert_true(window._text.text.contains("8-12"))
	session.receive(Opcodes.SMSG_DUNGEON_OFFER, {"dungeon_id": 0, "name": "", "description": "", "min_level": 0, "max_level": 0, "players_inside": 0, "bosses_killed": 0, "bosses_total": 0})
	assert_false(window.visible)
	_offer(1)
	assert_true(window._reset.visible, "somebody is dead inside: it can be reset")


func test_going_in_shows_the_loading_screen_and_then_the_bosses() -> void:
	_offer()
	hud.extras.dungeon_window._enter.pressed.emit()
	Game.world.poll()
	assert_true(hud.loading.active and hud.loading.visible, "until the land arrives")
	assert_eq(screen.view.map_id, 2)
	assert_ne(hud.loading._sentence.text, "")
	assert_false(hud.extras.dungeon_window.visible)
	assert_true(hud.blocks_movement())
	var until := Time.get_ticks_msec() + 20000
	while hud.loading.active and Time.get_ticks_msec() < until:
		await get_tree().process_frame
	assert_false(hud.loading.visible)
	hud.extras._dungeon_button.pressed.emit()
	var texts := hud.extras.dungeon_window._bosses.get_children().filter(func(n: Node) -> bool: return not n.is_queued_for_deletion()).map(func(l: Label) -> String: return l.text)
	assert_eq(texts.size(), 2)
	assert_true(String(texts[0]).contains("El Campanero"))
	hud.extras.dungeon_window._leave.pressed.emit()
	Game.world.poll()
	assert_eq(screen.view.map_id, 1)
	assert_false(screen.systems.dungeon.is_inside())


func test_what_the_server_refuses_is_told_in_the_window() -> void:
	_offer()
	session.receive(Opcodes.SMSG_DUNGEON_RESULT, {"dungeon_id": 1, "result": Opcodes.DungeonResult.DUNGEON_LEVEL_TOO_LOW})
	assert_eq(tr(hud.extras.dungeon_window._status.text), tr("DUNGEON_LEVEL_TOO_LOW"))


func test_the_loading_screen_tells_where_we_go_and_when_the_server_is_slow() -> void:
	var loading := hud.loading
	loading.begin("Cripta de la Marea")
	assert_eq(loading.place(), "Cripta de la Marea")
	loading.update(false, 0.4, 1.0)
	assert_eq(loading._state.text, "WORLD_LOADING")
	assert_almost_eq(loading.progress, 0.4, 0.001)
	loading.update(false, 0.2, LoadingScreen.SLOW_SECONDS)
	assert_eq(loading._state.text, "LOADING_WAITING")
	assert_almost_eq(loading.progress, 0.4, 0.001, "it never goes back")
	loading.update(true, 1.0, 0.1)
	assert_false(loading.visible)
