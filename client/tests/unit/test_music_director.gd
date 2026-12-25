extends GutTest
## S6: the music changes with fades, rests now and then and gives way to bosses.

var music: MusicDirector


func before_each() -> void:
	music = MusicDirector.new()
	music.wait_for_files = true
	add_child_autofree(music)
	music.set_process(false)  # the time is ours


func _advance(seconds: float, step: float = 0.1) -> void:
	for i in int(seconds / step):
		music._process(step)


func test_it_starts_little_by_little() -> void:
	music.want(["forest"])
	_advance(0.2)
	assert_eq(music.current, "forest")
	assert_between(music.level(), 0.01, 0.3)
	_advance(4.0)
	assert_eq(music.level(), 1.0)
	assert_true(music._players[music._active].playing)
	assert_eq(music._players[0].bus, &"Music")


func test_a_border_does_not_change_it_at_once() -> void:
	music.want(["forest"])
	_advance(5.0)
	music.want(["coast"])
	_advance(2.0)
	music.want(["forest"])
	_advance(10.0)
	assert_eq(music.current, "forest", "we came back in time")
	music.want(["coast"])
	_advance(5.0)
	assert_eq(music.current, "coast")
	assert_true(music._players[0].playing and music._players[1].playing, "one goes while the other comes")
	_advance(5.0)
	assert_false(music._players[1 - music._active].playing, "the old one is no longer read")


func test_a_boss_does_not_wait_and_does_not_rest() -> void:
	music.want(["forest"])
	_advance(5.0)
	music.want(["boss"], true)
	_advance(0.2)
	assert_eq(music.current, "boss")
	_advance(1200.0, 1.0)
	assert_eq(music.current, "boss", "as long as the fight lasts")
	music.play_once("victory")
	music.want(["forest"])
	_advance(1.0)
	assert_eq(music.current, "victory")
	_advance(SoundBank.seconds("music/victory"))
	assert_eq(music.current, "", "only once")
	_advance(30.0)
	assert_eq(music.current, "forest", "and what was before")


func test_another_boss_does_not_wait_for_the_victory() -> void:
	music.want(["forest"])
	_advance(5.0)
	music.play_once("victory")
	_advance(5.0)
	music.want(["boss"], true)
	_advance(0.3)
	assert_eq(music.current, "boss")


func test_a_boss_also_cuts_a_silence() -> void:
	music.want([])
	_advance(5.0)
	assert_eq(music.current, "")
	music.want(["boss"], true)
	_advance(0.3)
	assert_eq(music.current, "boss")


func test_between_pieces_there_is_silence_and_they_take_turns() -> void:
	music.want(["coast", "moor"])
	_advance(1.0)
	var length: float = SoundBank.seconds("music/coast") * MusicDirector.rules("coast")["plays"]
	assert_eq(music.current, "coast")
	_advance(length, 0.5)
	assert_eq(music.current, "")
	assert_gt(music.silence, 40.0, "a good while")
	_advance(5.0)
	assert_eq(music.level(), 0.0)
	_advance(110.0, 0.5)
	assert_eq(music.current, "moor", "not the same one again")


func test_all_the_pieces_of_the_data_exist() -> void:
	var data := AmbienceData.data()
	var asked: Array = data["menu"]["music"] + data["inn"]["music"] + data["boss"]["music"] + data["victory"]["music"] + data["dungeon_default"]["music"]
	var layers: Array = data["menu"]["ambience"].keys() + data["inn"]["ambience"].keys() + data["ghost"]["ambience"].keys() + data["dungeon_default"]["ambience"].keys()
	for zone: String in data["zones"]:
		asked += AmbienceData.zone(zone.to_int())["music"]
	for family: Dictionary in data["families"].values():
		asked += family["music"]
		layers += family["day"].keys() + family["night"].keys()
		assert_true(data["climates"].has(family["climate"]))
	for dungeon: Dictionary in data["dungeons"].values():
		asked += dungeon["music"]
		layers += dungeon["ambience"].keys()
	for weather: Dictionary in data["weather"].values():
		layers += weather.get("sound", {}).keys()
	for piece in asked:
		assert_true(SoundBank.files().has("music/" + piece), piece)
	for layer in layers:
		assert_true(SoundBank.files().has("ambience/" + layer), layer)
	for piece in data["pieces"]:
		assert_true(piece == "default" or SoundBank.files().has("music/" + piece), piece)
	for place in data["object_sounds"].values():
		assert_true(SoundBank.files().has("place/" + place), place)


## The table of zones of juego-completo.md, and the eight dungeons.
func test_every_zone_and_dungeon_has_its_own() -> void:
	for id in range(1, 9) + range(11, 19) + [20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32, 33, 34, 36, 40, 41]:
		assert_true(AmbienceData.data()["zones"].has(str(id)), "zone %d" % id)
	for id in range(1, 9):
		assert_true(AmbienceData.data()["dungeons"].has(str(id)), "dungeon %d" % id)
	assert_eq(AmbienceData.zone(9999)["music"], AmbienceData.data()["families"]["moor"]["music"], "a zone nobody has described")
