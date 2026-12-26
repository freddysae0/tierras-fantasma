extends GutTest
## T10a: the fights with a boss. The warning of danger always sounds, and each
## boss puts its own under it or in the blow.

const SPELL_SOUNDS := "res://data/spell_sounds.json"
const CREATURES := "../server/data/s08_creatures/creature_templates"
const SCRIPTS := "../server/data/s08_creatures/scripts"
const WorldSession := preload("res://tests/support/world_session.gd")

const BOSS := 700
const RAT_QUEEN := 3102
const FOREMAN := 3201
const CLOCKMAKER := 3603
const NOBODY := 1  # a boss without sounds of its own
const START := Opcodes.EncounterState.ENCOUNTER_START
const PHASE := Opcodes.EncounterState.ENCOUNTER_PHASE
const SAFE := Opcodes.GroundStyle.GROUND_SAFE
const FIRE := Opcodes.GroundStyle.GROUND_FIRE
const LINE := Opcodes.GroundShape.GROUND_LINE

var session: RefCounted
var screen: Node
var sounds: WorldSounds
var sfx: SfxPlayer
var _time := 500000.0
var _zone_id := 0


func before_each() -> void:
	session = WorldSession.new(self)
	screen = await session.start()
	var ambience: WorldAmbience = screen.get_node("WorldAmbience")
	ambience.set_process(false)  # poll() is ours
	sounds = ambience.sounds
	sfx = Audio.sfx
	sfx.wait_for_files = true
	_time += 1000.0
	sfx.now = func() -> float: return _time
	sfx._last_time.clear()  # the clock of each file of tests is another one
	sfx.listener = screen.view.views[1].position
	sounds.set_ready()
	_quiet()


func after_each() -> void:
	session.stop()
	sfx.wait_for_files = false
	sfx.now = func() -> float: return Time.get_ticks_msec() / 1000.0
	sfx._last_time.clear()


func test_a_boss_starts_changes_and_ends() -> void:
	for pair in [[START, "boss_start"], [PHASE, "boss_phase"], [Opcodes.EncounterState.ENCOUNTER_WON, "boss_death"],
			[Opcodes.EncounterState.ENCOUNTER_RESET, "boss_reset"]]:
		_encounter(NOBODY, pair[0])
		_heard([pair[1]])


func test_a_phase_of_its_own_replaces_the_usual_one() -> void:
	_encounter(RAT_QUEEN, PHASE, 2)
	_heard(["ship_rats"])
	_encounter(3101, PHASE, 2)
	_heard(["boss_phase"])
	_encounter(3101, PHASE, 3)
	_heard(["boss_enrage"], "the script makes it furious there")


func test_the_danger_always_warns() -> void:
	_encounter(NOBODY, START)
	_quiet()
	_zone()
	sounds.poll()
	_heard(["danger"])
	_time += 2.0
	sounds.poll()
	_heard(["danger_hit"])
	_encounter(FOREMAN, START)
	_quiet()
	_zone({"style": FIRE})
	sounds.poll()
	_heard(["danger"])
	_time += 2.0
	sounds.poll()
	_heard(["mine_gas"], "its blow is that of the mine")


func test_a_safe_place_is_not_a_danger() -> void:
	_encounter(NOBODY, START)
	_quiet()
	_zone({"style": SAFE})
	sounds.poll()
	_heard(["danger_safe"])
	_time += 2.0
	sounds.poll()
	_heard([])
	_encounter(FOREMAN, START)
	_quiet()
	_zone({"style": SAFE})
	sounds.poll()
	_heard(["danger_safe", "mine_inhale"])


func test_the_zones_of_one_blow_are_one_sound() -> void:
	_encounter(NOBODY, START)
	_quiet()
	var me: Vector2 = screen.player.position
	for away in [9.0, 2.0, 5.0]:
		_zone({"x": me.x + away})
	sounds.poll()
	assert_eq(sfx.playing("danger"), 1)
	var at: Vector2 = sfx.world_voices.filter(func(v: SfxPlayer.Voice) -> bool: return v.sound == "danger")[0].node.global_position
	assert_almost_eq(at.x, (me.x + 2.0) * TerrainData.TILE_PIXELS, 1.0, "the nearest")
	_quiet()
	sounds.poll()
	assert_eq(sfx.playing("danger_hit"), 1)


func test_a_hand_of_a_clock_warns_once_and_then_ticks() -> void:
	_encounter(CLOCKMAKER, START)
	_quiet()
	_zone({"shape": LINE})
	sounds.poll()
	assert_eq(sfx.playing("danger"), 1)
	sfx.stop_all()
	for i in 4:
		_time += 0.7
		_zone({"shape": LINE})
		sounds.poll()
		assert_eq(sfx.playing("danger"), 0)
		assert_eq(sfx.playing("clock_tick"), 1)
		sfx.stop_all()
	_time += 5.0
	_zone({"shape": LINE})
	sounds.poll()
	assert_eq(sfx.playing("danger"), 1, "another one")


func test_another_blow_warns_although_a_hand_is_moving() -> void:
	_encounter(CLOCKMAKER, START)
	_zone({"shape": LINE, "size_b": 1.0})
	_time += 0.6
	_zone({"shape": LINE, "size_b": 1.0})
	sounds.poll()
	sfx.stop_all()
	_time += 0.3
	_zone({"shape": LINE, "size_b": 4.0})
	sounds.poll()
	assert_eq(sfx.playing("danger"), 1)


func test_a_zone_that_is_taken_away_does_not_strike() -> void:
	_encounter(NOBODY, START)
	_zone()
	sounds.poll()
	_receive(Opcodes.SMSG_GROUND_ZONE_REMOVED, {"zone_id": _zone_id})
	_quiet()
	sounds.poll()
	_heard([])


## What the data say of each boss is what its script does.
func test_the_bosses_and_their_zones_exist() -> void:
	var root := ProjectSettings.globalize_path("res://")
	var creatures := root.path_join(CREATURES).simplify_path()
	var scripts := {}
	for file in DirAccess.get_files_at(creatures):
		var read: Variant = JSON.parse_string(FileAccess.get_file_as_string(creatures.path_join(file)))
		for list in (read.values() if read is Dictionary else [read]):
			if list is Array:
				for creature in list:
					if creature is Dictionary and creature.get("script", "") != "":
						scripts[str(int(creature["entry"]))] = creature["script"]
	var bosses: Dictionary = JSON.parse_string(FileAccess.get_file_as_string(SPELL_SOUNDS))["bosses"]
	assert_gt(bosses.size(), 20)
	for entry: String in bosses:
		assert_has(scripts, entry)
		var script := FileAccess.get_file_as_string(root.path_join(SCRIPTS).simplify_path().path_join(scripts.get(entry, "") + ".json"))
		var phases: Array = JSON.parse_string(script)["phases"]
		var asked := []
		for phase: String in bosses[entry].get("phases", {}):
			assert_between(int(phase), 2, phases.size(), "the first is the start: " + entry)
			asked.append(bosses[entry]["phases"][phase])
		for rule: Dictionary in bosses[entry].get("zones", []):
			assert_true(Opcodes.GroundStyle.has(rule.get("style", "GROUND_DANGER")), entry)
			assert_true(Opcodes.GroundShape.has(rule.get("shape", "GROUND_LINE")), entry)
			var style := String(rule.get("style", "GROUND_DANGER")).trim_prefix("GROUND_").to_lower()
			assert_true(style == "danger" or script.contains('"style": "%s"' % style) or (style == "safe" and script.contains('"safe": true')), "%s %s" % [entry, style])
			for when in ["zone", "zone_hit", "step"]:
				asked.append(rule.get(when, ""))
		for sound: String in asked:
			assert_true(sound == "" or not SoundBank.takes(sound).is_empty(), sound)


func _encounter(entry: int, state: int, phase: int = 1) -> void:
	_receive(Opcodes.SMSG_ENCOUNTER, {"boss_guid": BOSS, "template_id": entry, "state": state, "phase": phase})


## A zone of the boss, that strikes in 1.5 s.
func _zone(more: Dictionary = {}) -> void:
	_zone_id += 1
	var me: Vector2 = screen.player.position
	var f := {"zone_id": _zone_id, "caster_guid": BOSS, "x": me.x + 1.0, "y": me.y, "size_a": 2.0, "warn_ms": 1500}
	f.merge(more, true)
	_receive(Opcodes.SMSG_GROUND_ZONE, f)


func _heard(expected: Array, why: String = "") -> void:
	var names := {}
	for v in sfx.world_voices + sfx.interface_voices:
		if not v.is_free(_time):
			names[v.sound] = true
	var heard := names.keys()
	heard.sort()
	expected.sort()
	assert_eq(heard, expected, why)
	_quiet()


func _quiet() -> void:
	sfx.stop_all()
	_time += 2.0


## The fields a test does not care about go at zero.
func _receive(opcode: int, fields: Dictionary) -> void:
	var all := {}
	for f in Opcodes.FIELDS[opcode]:
		all[f[0]] = "" if f[1] == "string" else ([] if f[1] == "array" else 0)
	all.merge(fields, true)
	session.receive(opcode, all)
