extends GutTest
## S6 (juego-completo.md): the files of the sound, their rules and their names.

const SURFACES := ["grass", "dirt", "sand", "stone", "wood", "snow", "mud", "water", "metal", "flesh", "leaves", "bone", "ice", "parchment"]


func test_every_file_of_the_manifest_loads_and_lasts_what_it_says() -> void:
	assert_gt(SoundBank.files().size(), 200)
	for id: String in SoundBank.files():
		var entry: Dictionary = SoundBank.files()[id]
		var stream := SoundBank.stream(id, true)
		if stream == null:
			fail_test("%s does not load" % id)
			continue
		assert_almost_eq(stream.get_length(), float(entry["seconds"]), 0.05, id)
		assert_eq((stream as AudioStreamOggVorbis).loop, entry["kind"] != "sfx", "only what is long starts again: " + id)


## The game decodes the end and the start again without a jump, even in pitch.
func test_a_loop_joins_inside_the_engine() -> void:
	for id: String in ["ambience/sea", "music/inn", "place/fire"]:
		var stream := SoundBank.stream(id, true)
		var playback := stream.instantiate_playback()
		playback.start(stream.get_length() - 0.25)
		var heard := playback.mix_audio(44100.0 / AudioServer.get_mix_rate(), int(AudioServer.get_mix_rate() * 0.5))
		assert_gt(heard.size(), 1000, id)
		var steps: Array[float] = []
		var silent := 0
		for i in range(1, heard.size()):
			steps.append(absf(heard[i].x - heard[i - 1].x))
			silent = silent + 1 if heard[i] == Vector2.ZERO else 0
			if silent > 200:
				break
		assert_lt(silent, 200, "it goes on after the end: " + id)
		steps.sort()
		assert_lt(steps.back(), steps[int(steps.size() * 0.99)] * 6.0 + 0.02, "no click: " + id)
		playback.stop()


func test_every_rule_talks_about_sounds_that_exist() -> void:
	var names := {}
	for id: String in SoundBank.files():
		if id.begins_with("sfx/"):
			names[id.trim_prefix("sfx/").rsplit("_", true, 1)[0]] = true
	for rule: String in SoundBank.rules()["sounds"]:
		assert_true(names.keys().any(func(n: String) -> bool: return n.begins_with(rule)), rule)
	for terrain in SoundBank.rules()["steps"]:
		assert_true(SURFACES.has(SoundBank.rules()["steps"][terrain]), terrain)
	for surface in SURFACES:
		assert_gt(SoundBank.takes("step_" + surface).size(), 2, "steps are not all the same: " + surface)
	for voice in SoundBank.rules()["voices"].values() + SoundBank.rules()["voices_by_word"].values() + [SoundBank.rules()["voice_default"]]:
		for what in ["alert", "hurt", "death"]:
			assert_false(SoundBank.takes("%s_%s" % [voice, what]).is_empty(), "%s_%s" % [voice, what])
	for school in SoundBank.rules()["schools"]:
		assert_false(SoundBank.takes(school + "_cast").is_empty(), school)
		assert_false(SoundBank.takes(school + "_go").is_empty(), school)
		assert_true(school == "physical" or not SoundBank.takes(school + "_hit").is_empty(), school)


## A name mistyped in the code would be silence, without any error.
func test_every_sound_the_code_asks_for_exists() -> void:
	var call := RegEx.create_from_string("(?:_ours|_at|_by_unit|Audio\\.play|sfx\\.play|_sfx\\.play)\\(\"(\\w+)\"")
	var asked := 0
	for path in ["res://audio/world_sounds.gd", "res://audio/footsteps.gd", "res://audio/ui_sounds.gd", "res://ambience/world_ambience.gd"]:
		for found in call.search_all(FileAccess.get_file_as_string(path)):
			var sound := found.get_string(1)
			asked += 1
			assert_true(sound.ends_with("_") or not SoundBank.takes(sound).is_empty(), "%s in %s" % [sound, path])
	# In these, also the names of an "a if … else b".
	call = RegEx.create_from_string("(?:_ours|_at|_by_unit|_finished|_npc_says|_click|play|emit)\\((.*)\\)")
	var quoted := RegEx.create_from_string("(?<!\\[|get\\(|ends_with\\()\"(\\w+)\"(?!\\])")
	for path in ["res://audio/event_sounds.gd", "res://audio/footsteps.gd", "res://audio/ui_sounds.gd", "res://audio/stray_sounds.gd", "res://ambience/world_ambience.gd",
			"res://ui/hud/chat_frame.gd", "res://ui/windows/inventory_slot_view.gd", "res://screens/login/login_screen.gd",
			"res://screens/character_create/character_create.gd", "res://screens/character_select/character_select.gd"]:
		for found in call.search_all(FileAccess.get_file_as_string(path)):
			for literal in quoted.search_all(found.get_string(1)):
				var sound := literal.get_string(1)
				asked += 1
				assert_true(sound.ends_with("_") or not SoundBank.takes(sound).is_empty(), "%s in %s" % [sound, path])
	assert_gt(asked, 40)
	var listed: Array = UiSounds.WINDOW_SOUNDS + EventSounds.LOOT_BY_QUALITY + WorldAmbience.CROWD.values()
	for windows: Array in SoundBank.rules()["windows"].values():
		listed += windows.filter(func(sound: String) -> bool: return sound != "")
	for list in ["equip", "use", "craft", "steps_by_art"]:
		listed += SoundBank.rules()[list].values()
	for sound: String in listed + ["hit_crit", "hit_armor", "hit_flesh", "hit_blunt", "parry", "block", "arrow_shot", "arrow_hit",
			"gather_herb", "gather_ore", "quest_progress", "quest_ready", "quest_fail", "quest_done", "level_up", "boss_start", "boss_phase"]:
		assert_false(SoundBank.takes(sound).is_empty(), sound)


func test_all_the_terrains_have_steps() -> void:
	for id in TerrainData.ids():
		if TerrainData.is_walkable(id):
			assert_true(SoundBank.rules()["steps"].has(TerrainData.code(id)), TerrainData.code(id))


func test_the_longest_rule_wins() -> void:
	var step := SoundBank.definition("step_water")
	assert_eq(step["volume_db"], SoundBank.rules()["sounds"]["step_water"]["volume_db"], "its own volume")
	assert_eq(step["range"], SoundBank.rules()["sounds"]["step_"]["range"], "the rest, that of all the steps")
	assert_eq(SoundBank.definition("something new"), SoundBank.rules()["default"])


func test_creatures_and_people_have_their_voice() -> void:
	var creature := {"type": Opcodes.ObjectType.OBJECT_CREATURE, "template_id": 900000, "race_id": 0, "body_type": 0}
	assert_eq(UnitVoice.of(creature, {"sprite_key": "mob.wolf@white"}), "wolf")
	assert_eq(UnitVoice.of(creature, {"sprite_key": "creature/bandit"}), "highwayman")
	assert_eq(UnitVoice.of(creature, {"sprite_key": "mob.bone_dragon"}), "lindworm", "not in the list yet: by its name")
	assert_eq(UnitVoice.of(creature, {"sprite_key": "mob.never_seen"}), SoundBank.rules()["voice_default"])
	var orc := {"type": Opcodes.ObjectType.OBJECT_PLAYER, "template_id": 0, "race_id": 5, "body_type": 0}
	var woman := orc.duplicate()
	woman["body_type"] = 1
	assert_eq(UnitVoice.of(orc, {}), "orc_m")
	assert_eq(UnitVoice.of(woman, {}), "orc_f")
	assert_eq(UnitVoice.of({"type": Opcodes.ObjectType.OBJECT_GAMEOBJECT}, {}), "", "a plant says nothing")
