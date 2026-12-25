extends GutTest
## T5, point 1: the quests are followed without opening the log, and the maps
## say where to go (juego-completo.md, S6).

const WorldSession := preload("res://tests/support/world_session.gd")
const QUEST := 501

var session: RefCounted
var screen: Node
var hud: Hud
var giver := 0


func before_each() -> void:
	get_tree().root.size = Vector2i(960, 540)
	session = WorldSession.new(self)
	screen = await session.start()
	hud = screen.hud
	for guid in screen.view.views:
		if screen.view.views[guid].fields["name"] == "Hermano Anselmo":
			giver = guid


func after_each() -> void:
	session.stop()


func _accept() -> void:
	Game.world.send_fields(Opcodes.CMSG_QUESTGIVER_HELLO, {"npc_guid": giver})
	Game.world.poll()
	screen.quests.open_quest(giver, {"quest_id": QUEST, "status": Opcodes.QuestGiverStatus.QUESTGIVER_AVAILABLE})
	Game.world.poll()
	screen.quests.accept(giver, QUEST)
	Game.world.poll()


func _texts() -> Array:
	return hud.extras.tracker.find_children("*", "Label", true, false).map(func(l: Label) -> String: return l.text)


func _kill(count: int) -> void:
	session.receive(Opcodes.SMSG_QUESTUPDATE_PROGRESS, {"quest_id": QUEST, "index": 0, "current": count, "required": 3})


func _areas(at: Vector2, radius: float = 5.0) -> void:
	session.receive(Opcodes.SMSG_QUEST_AREAS, {"quest_id": QUEST, "areas": [
		{"objective": 0, "map_id": 1, "x": at.x, "y": at.y, "radius": radius},
		{"objective": QuestController.TURN_IN, "map_id": 1, "x": 10.5, "y": 10.5, "radius": 0.0}]})


func test_the_tracker_follows_a_quest_without_opening_the_log() -> void:
	var tracker := hud.extras.tracker
	assert_false(tracker.visible, "nothing to follow yet")
	_accept()
	assert_true(tracker.visible)
	assert_has(_texts(), "Jabalíes en el camino")
	assert_has(_texts(), "0/3 Jabalíes muertos")
	_kill(2)
	assert_has(_texts(), "2/3 Jabalíes muertos")
	assert_false(hud.quest_log_window.visible)
	session.receive(Opcodes.SMSG_QUESTUPDATE_COMPLETE, {"quest_id": QUEST})
	assert_has(_texts(), tr("TRACKER_TURN_IN"))


func test_the_tracker_folds_and_a_click_opens_the_log() -> void:
	_accept()
	var tracker := hud.extras.tracker
	tracker._header.pressed.emit()
	assert_false(tracker._list.visible, "folded")
	assert_true(tracker.visible, "its header stays")
	tracker._header.pressed.emit()
	assert_true(tracker._list.visible)
	var click := InputEventMouseButton.new()
	click.button_index = MOUSE_BUTTON_LEFT
	click.pressed = true
	tracker.gui_input.emit(click)
	assert_true(hud.quest_log_window.visible)


func test_it_shows_eight_quests_at_most_and_covers_nothing() -> void:
	var entries := []
	for i in 12:
		entries.append({"slot": i, "quest_id": 900 + i, "title": "Una misión con un nombre bastante largo %d" % i, "state": Opcodes.QuestState.QUEST_INCOMPLETE,
			"seconds_left": 0, "progress0": 1, "progress1": 2, "progress2": 3, "progress3": 4})
	session.receive(Opcodes.SMSG_QUEST_LOG, {"max_entries": 20, "entries": entries})
	await get_tree().process_frame
	await get_tree().process_frame
	assert_eq(hud.extras.tracker.tracked().size(), QuestTracker.MAX_QUESTS)
	var area := hud.extras.tracker.get_global_rect()
	assert_true(Rect2(0, 0, 960, 540).encloses(area), str(area))
	for other: Control in [hud.minimap, hud._bell, hud.find_child("BagsButton", true, false)]:
		assert_false(area.intersects(other.get_global_rect()), "over %s: %s" % [other.name, area])


func test_the_maps_mark_the_missing_objective_and_then_who_to_go_back_to() -> void:
	_accept()
	_areas(Vector2(36.5, 32.5))
	var goals := screen.systems.marks.goals() as Array
	assert_eq(goals.size(), 1, "only what is left to do")
	assert_eq(goals[0]["at"], Vector2(36.5, 32.5))
	assert_false(goals[0]["turn_in"])
	assert_eq(hud.minimap.goals().size(), 1, "it fits in the minimap")
	session.receive(Opcodes.SMSG_QUESTUPDATE_COMPLETE, {"quest_id": QUEST})
	goals = screen.systems.marks.goals()
	assert_eq(goals.map(func(g: Dictionary) -> bool: return g["turn_in"]), [true])


func test_an_arrow_on_the_edge_points_to_a_far_goal() -> void:
	_accept()
	hud.minimap.player_position = Vector2(32.5, 32.5)
	_areas(Vector2(32.5 + 200.0, 32.5))
	var mark := hud.minimap.goal_mark()
	assert_true(mark["shown"])
	assert_almost_eq((mark["out"] as Vector2).angle(), 0.0, 0.01, "to the east")
	_areas(Vector2(33.5, 32.5))
	assert_false(hud.minimap.goal_mark()["shown"], "we are already there")


func test_a_quest_giver_is_told_apart_by_its_sign() -> void:
	await get_tree().process_frame
	var e: EntityView = screen.view.views[giver]
	assert_eq(e.quest_marker, ["!", "gold"])
	var pictures := {}
	for marker in [["!", "gold"], ["?", "gold"], ["?", "text_dim"]]:
		var key: String = QuestSign.PICTURES[marker[0] + marker[1]]
		assert_false(FxSprite.frames_of(key).is_empty(), key)
		pictures[key] = true
	assert_eq(pictures.size(), 3, "one drawing for each")
	hud.minimap.player_position = Vector2(32.5, 32.5)
	assert_eq(hud.minimap.givers().map(func(g: Dictionary) -> String: return g["sign"]), ["!"])


func test_a_new_level_asks_the_givers_again() -> void:
	var asked := []
	Game.mock_server.overrides[Opcodes.CMSG_QUESTGIVER_STATUS_QUERY] = func(f: Dictionary, _c: Dictionary) -> Array:
		asked.append(f["npc_guid"])
		return []
	screen.units.leveled_up.emit(13)
	Game.world.poll()
	assert_has(asked, giver)


func test_the_texts_of_the_quests_survive_the_session() -> void:
	var path := "user://test_quests.json"
	DirAccess.remove_absolute(ProjectSettings.globalize_path(path))
	QuestTexts.new(path).learn(7, "Una", [{"text": "Lobos muertos", "count": 4, "type": 0}])
	var known := QuestTexts.new(path).objectives(7)
	assert_eq([known[0]["text"], int(known[0]["count"])], ["Lobos muertos", 4])
	DirAccess.remove_absolute(ProjectSettings.globalize_path(path))


func test_the_log_window_tells_each_objective() -> void:
	_accept()
	hud.quest_log_window.open()
	var lines := hud.quest_log_window.find_children("*", "Label", true, false).map(func(l: Label) -> String: return l.text.strip_edges())
	assert_has(lines, "0/3 Jabalíes muertos")
