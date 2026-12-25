extends GutTest
## The loose sounds of each place: few, around us, and what fits there.

var sfx: SfxPlayer
var _time := 1000.0


func before_each() -> void:
	sfx = Audio.sfx
	sfx.wait_for_files = true
	sfx.now = func() -> float: return _time
	sfx._last_time.clear()
	sfx.listener = Vector2.ZERO
	sfx.stop_all()


func after_each() -> void:
	sfx.stop_all()
	sfx.wait_for_files = false
	sfx.now = func() -> float: return Time.get_ticks_msec() / 1000.0
	sfx._last_time.clear()


func test_each_place_has_its_own_by_day_and_by_night() -> void:
	assert_has(StraySounds.sounds_of(_now()), "gull", "the coast")
	assert_does_not_have(StraySounds.sounds_of(_now({"night": true})), "gull")
	assert_has(StraySounds.sounds_of(_now({"zone_id": 3})), "songbird", "the forest")
	assert_has(StraySounds.sounds_of(_now({"zone_id": 3, "night": true})), "owl")
	assert_has(StraySounds.sounds_of(_now({"zone_id": 2, "night": true})), "wolf_far", "the mountain")
	assert_has(StraySounds.sounds_of(_now({"zone_id": 23})), "frog", "the marsh")
	assert_has(StraySounds.sounds_of(_now({"zone_id": 34})), "cicada", "the desert")
	assert_has(StraySounds.sounds_of(_now({"zone_id": 30})), "whisper", "the torn lands")
	assert_has(StraySounds.sounds_of(_now({"indoors": true, "dungeon_id": 1})), "wood_creak", "the ship")
	assert_has(StraySounds.sounds_of(_now({"indoors": true, "dungeon_id": 2})), "stone_drip", "the cave")


func test_a_downpour_a_boss_and_death_silence_them() -> void:
	assert_eq(StraySounds.sounds_of(_now({"weather": {"kind": "rain", "strength": 1.0}})), {})
	assert_eq(StraySounds.sounds_of(_now({"weather": {"kind": "storm", "strength": 1.0}})), {})
	assert_has(StraySounds.sounds_of(_now({"weather": {"kind": "rain", "strength": 0.2}})), "gull", "a drizzle does not")
	assert_eq(StraySounds.sounds_of(_now({"boss": true, "indoors": true, "dungeon_id": 2})), {})
	assert_eq(StraySounds.sounds_of(_now({"ghost": true})), {})


func test_they_are_few_and_around_us() -> void:
	var stray := StraySounds.new(sfx)
	var times: Array[float] = []
	for i in 1200:  # ten minutes
		_time += 0.5
		var before := sfx.playing()
		stray.poll(0.5, _now(), Vector2.ZERO)
		if sfx.playing() > before:
			times.append(_time)
			for v in sfx.world_voices:
				if v.started == _time:
					assert_gt((v.node as Node2D).global_position.length(), 4.0 * TerrainData.TILE_PIXELS, "not on top of us")
	assert_between(times.size(), 14, 40)
	for i in range(1, times.size()):
		assert_gte(times[i] - times[i - 1], 15.0)


func test_what_the_data_ask_for_exists_and_is_heard_from_there() -> void:
	var data := AmbienceData.data()
	var places: Array = data["dungeons"].values() + [data["dungeon_default"]]
	for zone in data["families"].values() + data["zones"].values():
		if zone is Dictionary and zone.has("stray"):
			places += [{"stray": zone["stray"]["day"]}, {"stray": zone["stray"]["night"]}]
	var heard := {}
	for place: Dictionary in places:
		heard.merge(place.get("stray", {}))
	assert_eq(heard.size(), 10)
	for sound: String in heard:
		assert_false(SoundBank.takes(sound).is_empty(), sound)
		assert_gt(float(SoundBank.definition(sound)["range"]), float(data["stray"]["tiles"][1]), sound)


func _now(more: Dictionary = {}) -> Dictionary:
	return {"zone_id": 1, "dungeon_id": 0, "indoors": false, "ghost": false, "night": false,
		"weather": {"kind": "clear", "strength": 0.0}, "boss": false}.merged(more, true)
