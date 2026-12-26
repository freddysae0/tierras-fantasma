extends GutTest
## S6: what happens in the world is heard and seen. With the real screen of
## the world against the simulated server.

const WorldSession := preload("res://tests/support/world_session.gd")

var session: RefCounted
var screen: Node
var ambience: WorldAmbience
var sfx: SfxPlayer
var _time := 1000.0


func before_each() -> void:
	session = WorldSession.new(self)
	screen = await session.start()
	ambience = screen.get_node("WorldAmbience")
	sfx = Audio.sfx
	sfx.wait_for_files = true
	_time += 1000.0
	sfx.now = func() -> float: return _time
	sfx._last_time.clear()  # the clock of each file of tests is another one
	ambience.sounds.chance = func() -> float: return 1.0  # nobody shouts
	ambience.sounds.set_ready()
	ambience.events.set_ready()
	sfx.stop_all()


func after_each() -> void:
	session.stop()
	sfx.wait_for_files = false
	sfx.now = func() -> float: return Time.get_ticks_msec() / 1000.0
	sfx._last_time.clear()


## A creature next to us, that we have seen alive.
func _wolf(guid: int = 900) -> void:
	var me: Vector2 = screen.player.position
	var fields := WorldSession.creature(guid, 990001, me.x + 1.0, me.y)
	screen.creatures.templates[990001] = {"entry": 990001, "sprite_key": "mob.wolf", "name": "Lobo"}
	session.receive(Opcodes.SMSG_OBJECT_CREATE, fields)
	_receive(Opcodes.SMSG_UNIT_HEALTH, {"guid": guid, "health": 40, "max_health": 40})


func _hit(attacker: int, victim: int, more: Dictionary = {}) -> void:
	_time += 1.0
	var f := {"attacker_guid": attacker, "victim_guid": victim, "spell_id": 0, "school": 0, "amount": 5,
		"blocked": 0, "hit_result": Opcodes.AttackHitResult.HIT_NORMAL, "critical": 0, "overkill": 0}
	f.merge(more, true)
	_receive(Opcodes.SMSG_DAMAGE_LOG, f)


func _choice(more: Dictionary = {}) -> Dictionary:
	var now := {"zone_id": 1, "dungeon_id": 0, "indoors": false, "ghost": false, "night": false, "near_inn": false, "water": 0.0,
		"weather": {"kind": "clear", "strength": 0.0}, "boss": false}
	now.merge(more, true)
	return WorldAmbience.choose(now)


func test_the_blows_sound_like_what_they_are() -> void:
	_wolf()
	_hit(1, 900)
	assert_eq(sfx.playing("swing"), 1)
	assert_eq(sfx.playing("hit_slash"), 1, "a warrior has a sword")
	_hit(900, 1)
	assert_eq(sfx.playing("hit_armor"), 1, "we wear clothes")
	_hit(1, 900, {"critical": 1})
	assert_eq(sfx.playing("hit_crit"), 1)
	sfx.stop_all()
	_hit(1, 900, {"hit_result": Opcodes.AttackHitResult.HIT_MISS, "amount": 0})
	assert_eq(sfx.playing("miss"), 1)
	assert_eq(sfx.playing(), 1, "a miss is only the air")
	_hit(1, 900, {"hit_result": Opcodes.AttackHitResult.HIT_PARRY, "amount": 0})
	assert_eq(sfx.playing("parry"), 1)
	_hit(1, 900, {"spell_id": 77, "school": 2})
	assert_eq(sfx.playing("fire_hit"), 1, "the school that the server says")
	assert_eq(ambience.sounds.spell_school(77), "fire", "and it is remembered for the casting")


func test_a_creature_warns_and_falls_only_once() -> void:
	_wolf()
	session.receive(Opcodes.SMSG_AI_REACTION, {"guid": 900, "reaction": Opcodes.AiReaction.AI_REACTION_AGGRO})
	assert_eq(sfx.playing("wolf_alert"), 1)
	_receive(Opcodes.SMSG_UNIT_HEALTH, {"guid": 900, "health": 0, "max_health": 40})
	assert_eq(sfx.playing("wolf_death"), 1)
	_time += 0.5
	_receive(Opcodes.SMSG_UNIT_HEALTH, {"guid": 900, "health": 0, "max_health": 40})
	assert_eq(sfx.playing("wolf_death"), 1)
	sfx.stop_all()
	_receive(Opcodes.SMSG_UNIT_HEALTH, {"guid": 901, "health": 0, "max_health": 40})
	assert_eq(sfx.playing(), 0, "a corpse that was already there makes no sound")


func test_rewards_have_their_sound() -> void:
	_receive(Opcodes.SMSG_MONEY_UPDATE, {"delta": 12})
	assert_eq(sfx.playing("money"), 1)
	_time += 5.0
	_receive(Opcodes.SMSG_MONEY_UPDATE, {"delta": 12, "delta_negative": 1})
	assert_eq(sfx.playing("money"), 0, "paying is not a prize")
	_receive(Opcodes.SMSG_QUEST_RESULT, {"result": Opcodes.QuestResult.QUEST_RESULT_ACCEPTED})
	assert_eq(sfx.playing("quest_accept"), 1)


func test_nothing_sounds_until_the_world_is_there() -> void:
	ambience.sounds._ready = false
	_wolf()
	_hit(1, 900)
	assert_eq(sfx.playing(), 0)


func test_a_boss_has_its_music_until_it_ends() -> void:
	_receive(Opcodes.SMSG_ENCOUNTER, {"state": Opcodes.EncounterState.ENCOUNTER_START})
	assert_true(ambience.in_boss_fight)
	assert_eq(sfx.playing("boss_start"), 1)
	_receive(Opcodes.SMSG_ENCOUNTER, {"state": Opcodes.EncounterState.ENCOUNTER_WON})
	assert_false(ambience.in_boss_fight)


func test_each_place_has_its_music_and_its_background() -> void:
	assert_eq(_choice()["music"][0], "coast")
	assert_true(_choice()["ambience"].has("field_day"))
	assert_true(_choice({"night": true})["ambience"].has("night"))
	assert_false(_choice()["ambience"].has("sea"), "inland")
	assert_almost_eq(_choice({"water": 0.8})["ambience"]["sea"], 0.8, 0.01)
	assert_eq(_choice({"zone_id": 11})["music"], ["city_seal"])
	assert_eq(_choice({"near_inn": true})["music"], ["inn"])
	assert_almost_eq(_choice({"weather": {"kind": "rain", "strength": 0.5}})["ambience"]["rain"], 0.4, 0.01)
	assert_eq(_choice({"indoors": true, "dungeon_id": 4})["ambience"].keys(), ["whale"], "no rain inside")
	for place in [[3, "scriptorium"], [5, "ossuary"], [7, "cathedral"], [8, "veil_heart"]]:
		assert_eq(_choice({"indoors": true, "dungeon_id": place[0]})["ambience"].keys(), [place[1]])
	assert_true(_choice({"zone_id": 15})["ambience"].has("city_veil"))
	assert_eq(_choice({"ghost": true})["ambience"].keys(), ["ghost_world"])
	assert_eq(WorldAmbience.object_sound(308), "torch")
	assert_eq(_choice({"ghost": true})["music"], [])
	var boss := _choice({"indoors": true, "dungeon_id": 4, "boss": true})
	assert_eq(boss["music"], ["boss"])
	assert_true(boss["urgent"])


func test_the_hour_comes_from_the_server() -> void:
	assert_true(ambience.clock.knows_server_time())
	assert_almost_eq(ambience.clock.hour(), 11.0, 0.02, "10:00 UTC is 11:00 in Madrid")


func test_names_and_numbers_are_not_darkened() -> void:
	_wolf()
	var wolf: EntityView = screen.view.views[900]
	assert_eq((wolf._name_label.material as CanvasItemMaterial).light_mode, CanvasItemMaterial.LIGHT_MODE_UNSHADED)
	assert_null(wolf.get_node("Body").material if wolf.has_node("Body") else null, "its body is")
	assert_ne(screen.hud.get_canvas(), screen.view.get_canvas(), "the interface is in another canvas")
	assert_eq(ambience.day_night.get_canvas(), screen.view.get_canvas())


func test_a_dungeon_has_its_own_light_and_no_weather() -> void:
	assert_false(ambience.is_indoors(), "the open world has sky, whatever its number")
	_receive(Opcodes.SMSG_DUNGEON_STATE, {"dungeon_id": 4})
	ambience._process(0.1)
	assert_true(ambience.is_indoors())
	assert_eq(ambience.weather["kind"], "clear")
	assert_eq(ambience.day_night.wanted(), Color("b08c98"))
	assert_eq(ambience.life.birds, "")
	_receive(Opcodes.SMSG_DUNGEON_STATE, {"dungeon_id": 0})
	assert_false(ambience.is_indoors())


func test_the_weather_can_be_turned_off() -> void:
	var utc := 1797328800.0
	while Weather.at(36, utc)["kind"] == "clear" or Weather.at(36, utc)["strength"] < 0.9:
		utc += 300.0
	ambience.clock.local_utc = func() -> float: return utc
	ambience.clock.hear_server({"bell_at_utc": int(utc), "seconds_left": 0})
	ambience.zone_id = 36
	ambience._process(0.1)
	assert_ne(ambience.weather["kind"], "clear")
	Settings.set_value("video", "weather", false)
	ambience._process(0.1)
	Settings.set_value("video", "weather", true)
	assert_eq(ambience.weather["kind"], "clear")


func test_walking_is_heard() -> void:
	var me: EntityView = screen.view.views[1]
	sfx.listener = me.position
	ambience.footsteps._process(0.05)
	var steps := {}  # by its number: a voice is used again once the step is over
	for i in 40:
		_time += 0.05
		me.position.x += 6.4
		ambience.footsteps._walk(me, 0.05)
		for v in sfx.world_voices:
			if v.sound.begins_with("step_") and v.started == _time:
				steps[v.id] = true
	assert_between(steps.size(), 4, 6, "one for each stride of the 256 pixels")


func test_the_volumes_of_options_rule() -> void:
	var before := [Settings.get_value("audio", "enabled"), Settings.get_value("audio", "sfx"), Game.args.mute]
	Game.args.mute = false
	var options: Control = screen.hud.options_window
	var slider: HSlider = options.find_child("Volume_sfx", true, false)
	slider.value = slider.min_value
	assert_true(AudioServer.is_bus_mute(AudioServer.get_bus_index("SFX")), "0 is silence")
	slider.value = 0.5
	assert_false(AudioServer.is_bus_mute(AudioServer.get_bus_index("SFX")))
	assert_almost_eq(AudioServer.get_bus_volume_db(AudioServer.get_bus_index("SFX")), linear_to_db(0.5), 0.2)
	var all: CheckBox = options.find_child("Switch_enabled", true, false)
	all.button_pressed = false
	assert_true(AudioServer.is_bus_mute(0), "all off")
	all.button_pressed = true
	assert_false(AudioServer.is_bus_mute(0))
	for bus in AudioBuses.BUSES:
		assert_eq(AudioServer.get_bus_send(AudioServer.get_bus_index(bus)), &"Master")
	Settings.set_value("audio", "enabled", before[0])
	Settings.set_value("audio", "sfx", before[1])
	Game.args.mute = before[2]
	AudioBuses.apply_settings()


func test_leaving_the_world_goes_back_to_the_music_of_the_menu() -> void:
	session.leave()
	assert_eq(Audio.music._wanted, ["menu"])
	assert_eq(sfx.playing(), 0)


## The fields a test does not care about go at zero.
func _receive(opcode: int, fields: Dictionary) -> void:
	var all := {}
	for f in Opcodes.FIELDS[opcode]:
		all[f[0]] = "" if f[1] == "string" else ([] if f[1] == "array" else 0)
	all.merge(fields, true)
	session.receive(opcode, all)
