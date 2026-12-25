extends GutTest
## T5, points 2 and 3: the big map with its zones and places, the banner of
## the zone and the new level (juego-completo.md, S6).

const WorldSession := preload("res://tests/support/world_session.gd")

var session: RefCounted
var screen: Node
var hud: Hud
var announcer: Announcer


func before_each() -> void:
	get_tree().root.size = Vector2i(960, 540)
	session = WorldSession.new(self)
	screen = await session.start()
	hud = screen.hud
	announcer = hud.extras.announcer
	announcer._waiting.clear()
	announcer._now = {}


func after_each() -> void:
	session.stop()


func _zone(id: int, zone_name: String, low: int, high: int) -> void:
	session.receive(Opcodes.SMSG_ZONE_CHANGED, {"zone_id": id, "name": zone_name, "min_level": low, "max_level": high, "owner": 1, "sanctuary": 0, "rest_area": 0, "pvp": 0})


func _shown() -> Dictionary:
	announcer._process(0.01)
	return announcer.current()


func test_the_map_names_the_zones_with_their_levels() -> void:
	hud.map_window.open()
	var labels := hud.map_window.zone_labels()
	assert_eq(labels.size(), 1)
	assert_eq(labels[0]["text"], "Campos de Prueba (8-14)")
	assert_eq(labels[0]["color"], UiTheme.color("difficulty_yellow"), "it is for our level, 12")


func test_the_colour_of_a_zone_depends_on_our_level() -> void:
	var tokens := [1, 6, 15, 25, 50].map(func(level: int) -> String: return PlacesState.level_token(level, 10, 20))
	assert_eq(tokens, ["difficulty_red", "difficulty_orange", "difficulty_yellow", "difficulty_green", "difficulty_grey"])


func test_the_map_shows_the_known_places_and_the_new_ones() -> void:
	hud.map_window.open()
	assert_eq(hud.map_window.place_marks().map(func(p: Dictionary) -> String: return p["name"]), ["Puerto Viejo", "Cementerio de San Roque", "Cripta de la Marea"])
	session.receive(Opcodes.SMSG_MAP_PLACES, {"more": 0, "places": [{"poi_id": 9, "kind": PlacesState.Kind.HAMLET, "zone_id": 901, "name": "La Aldehuela", "x": 34.5, "y": 34.5}]})
	assert_eq(hud.map_window.place_marks().size(), 4)
	var place: Dictionary = hud.map_window.place_marks().back()
	assert_eq(hud.map_window._place_name_at(place["at"]), "La Aldehuela", "the mouse over it tells its name")


func test_a_place_of_another_continent_is_not_on_this_map() -> void:
	# Zone 1 of the data is on map 0; the simulated world is map 1.
	session.receive(Opcodes.SMSG_MAP_PLACES, {"more": 0, "places": [{"poi_id": 9, "kind": 5, "zone_id": 1, "name": "Lejos", "x": 34.5, "y": 34.5}]})
	assert_false(hud.map_window.place_marks().any(func(p: Dictionary) -> bool: return p["name"] == "Lejos"))
	assert_eq(hud.map_window.zone_labels().size(), 1)


func test_entering_a_zone_shows_its_banner() -> void:
	_zone(5, "Marca Brava", 20, 30)
	var now := _shown()
	assert_eq(now["title"], "Marca Brava")
	assert_eq(now["token"], "difficulty_red", "too dangerous for a 12")
	assert_true(String(now["lines"][0]).contains("20-30"))
	assert_true(announcer.visible)


func _titles_waiting(kind: String) -> Array:
	return announcer._waiting.filter(func(w: Dictionary) -> bool: return w["kind"] == kind).map(func(w: Dictionary) -> String: return w["title"])


func test_walking_into_a_town_shows_its_name_once() -> void:
	announcer.paused = true
	var places: PlacesState = screen.systems.places
	places.places = {7: {"poi_id": 7, "kind": PlacesState.Kind.HAMLET, "zone_id": 901, "name": "La Aldehuela", "x": 100.0, "y": 100.0},
		8: {"poi_id": 8, "kind": PlacesState.Kind.GRAVEYARD, "zone_id": 901, "name": "Cementerio", "x": 200.0, "y": 100.0}}
	places._inside = 0
	watch_signals(places)
	var map: int = screen.view.map_id
	places.at(Vector2(130, 100), map)
	assert_signal_emit_count(places, "place_entered", 0, "still outside")
	for x in [111.0, 113.0, 111.0]:  # along its edge
		places.at(Vector2(x, 100), map)
	assert_signal_emit_count(places, "place_entered", 1)
	assert_eq(_titles_waiting("entry"), ["La Aldehuela"])
	places.at(Vector2(200, 100), map)
	assert_signal_emit_count(places, "place_entered", 1, "a graveyard has no banner")
	places.at(Vector2(100, 100), map)
	assert_signal_emit_count(places, "place_entered", 2, "coming back")


func test_going_into_a_dungeon_shows_its_name_once() -> void:
	announcer.paused = true
	var boss := {"template_id": 5, "name": "Jefe", "killed": 0}
	session.receive(Opcodes.SMSG_DUNGEON_STATE, {"dungeon_id": 3, "name": "Cripta de la Marea", "group_size": 1, "bosses": [boss]})
	assert_eq(_titles_waiting("entry"), ["Cripta de la Marea"])
	announcer._waiting.clear()
	session.receive(Opcodes.SMSG_DUNGEON_STATE, {"dungeon_id": 3, "name": "Cripta de la Marea", "group_size": 1, "bosses": [boss.merged({"killed": 1}, true)]})
	assert_eq(_titles_waiting("entry"), [], "a boss killed is not going in")


func test_only_the_last_zone_waits_and_a_place_discovered_too() -> void:
	announcer.paused = true
	_zone(5, "Una", 1, 5)
	_zone(6, "Otra", 1, 5)
	session.receive(Opcodes.SMSG_EXPLORATION, {"region_id": 3, "zone_id": 6, "name": "El Molino Hundido"})
	assert_eq(announcer._waiting.map(func(w: Dictionary) -> String: return w["title"]), ["Otra", "El Molino Hundido"])


func test_a_new_level_tells_what_we_gain() -> void:
	session.receive(Opcodes.SMSG_LEVELUP_INFO, {"new_level": 20, "health_delta": 18, "power_delta": 0,
		"stat_deltas": [{"delta": 2}, {"delta": 0}, {"delta": 1}, {"delta": 0}, {"delta": 0}], "new_spells_available": 2, "talent_points": 1})
	var now := _shown()
	assert_eq(now["title"], "Nivel 20")
	var text := "\n".join(now["lines"])
	assert_true(text.contains("+18 de salud") and text.contains("+2 Fuerza") and not text.contains("Agilidad"), text)
	assert_true(text.contains(tr("LEVEL_SPELLS").format({"n": 2})), text)
	assert_true(text.contains("(tecla N)"), text)


func test_a_new_level_has_its_effect_over_whoever_gets_it() -> void:
	session.receive(Opcodes.SMSG_LEVELUP_VISUAL, {"guid": 1, "new_level": 13})
	var fx := (screen.player_view as Node).get_children().filter(func(n: Node) -> bool: return n is FxSprite)
	assert_eq(fx.map(func(n: FxSprite) -> String: return n.fx_id), ["fx.levelup"])


func test_a_boss_goes_before_the_zone_which_comes_back() -> void:
	_zone(5, "Marca Brava", 20, 30)
	_shown()
	announcer.announce({"kind": "boss", "title": "¡Ahogaos!", "token": "chat_yell"}, true)
	assert_eq(announcer.current()["title"], "¡Ahogaos!")
	announcer._process(10.0)
	assert_eq(_shown()["title"], "Marca Brava")


func test_every_text_of_the_server_enums_exists() -> void:
	for all: Dictionary in [Opcodes.TalentResult, Opcodes.TradeReason, Opcodes.MailResult, Opcodes.SocialResult, Opcodes.ProfessionResult,
			Opcodes.GatherResult, Opcodes.CraftResult, Opcodes.DungeonResult, Opcodes.FriendStatus]:
		for key: String in all:
			if key.ends_with("_OK") or key == "TALENT_INFO":
				continue
			assert_ne(tr(key), key)
	for i in LoadingScreen.SENTENCES:
		assert_ne(tr("LOADING_LORE_%d" % (i + 1)), "LOADING_LORE_%d" % (i + 1))
	for list in ["professions", "ranks"]:
		for entry in ProfessionController.data()[list]:
			assert_false(ProfessionController.text_of(entry).contains("_"), entry["name_key"])
	for recipe in ProfessionController.data()["recipes"]:
		if recipe.get("station", "") != "":
			assert_ne(tr("PROF_STATION_" + recipe["station"]), "PROF_STATION_" + recipe["station"])
