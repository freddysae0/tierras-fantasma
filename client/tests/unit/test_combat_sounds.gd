extends GutTest
## T10a: a fight is heard as what it is. Each class has its own spells, each
## weapon its blow, each body its material, and we hear what happens to us.
## With the real screen of the world against the simulated server.

const WorldSession := preload("res://tests/support/world_session.gd")
const SPELL_SOUNDS := "res://data/spell_sounds.json"
const SERVER_SPELLS := "../server/data/s06_spells/spells"

const ME := 1
const WOLF := 900
const MISS := Opcodes.AttackHitResult.HIT_MISS
const DODGE := Opcodes.AttackHitResult.HIT_DODGE
## Spells of the game: what each one is, for the tests.
const FROST_SPIKE := 7002  # cast time, damage and slow
const PSYCHIC_SCREAM := 5510
const CHARGE_STUN := 1901  # it comes by itself after the charge
const ROT := 8002  # shadow, every 3 s
const RENEW := 5004  # heals little by little
const PRAYER := 5001
const WARD := 5003
const STEALTH := 4002
const STOUTNESS := 5103  # a blessing without a sound of its own

var session: RefCounted
var screen: Node
var ambience: WorldAmbience
var sounds: WorldSounds
var sfx: SfxPlayer
var _time := 1000.0


func before_each() -> void:
	session = WorldSession.new(self)
	screen = await session.start()
	ambience = screen.get_node("WorldAmbience")
	ambience.set_process(false)  # poll() is ours
	sounds = ambience.sounds
	sounds.chance = func() -> float: return 1.0  # nobody shouts
	sfx = Audio.sfx
	sfx.wait_for_files = true
	_time += 1000.0
	sfx.now = func() -> float: return _time
	sfx._last_time.clear()  # the clock of each file of tests is another one
	sfx.listener = screen.view.views[ME].position
	_receive(Opcodes.SMSG_UNIT_HEALTH, {"guid": ME, "health": 100, "max_health": 100})
	sounds.set_ready()
	_quiet()


func after_each() -> void:
	session.stop()
	sfx.wait_for_files = false
	sfx.now = func() -> float: return Time.get_ticks_msec() / 1000.0
	sfx._last_time.clear()


# --- The blows -----------------------------------------------------------------

func test_each_weapon_has_its_blow() -> void:
	_creature(WOLF, "mob.wolf")
	_player(20, 4)
	_player(21, 8)
	_hit(ME, WOLF)
	_heard(["swing", "hit_slash"], "a warrior with his sword")
	_hit(20, WOLF)
	_heard(["swing_dagger", "hit_stab"], "a rogue")
	_hit(21, WOLF)
	_heard(["swing_staff", "hit_blunt"], "a warlock")
	_hit(20, WOLF, {"critical": 1})
	_heard(["swing_dagger", "hit_crit"])


func test_what_we_carry_says_more_than_the_drawing() -> void:
	_creature(WOLF, "mob.wolf")
	sounds.inventory = screen.inventory
	_carry(14, 6)
	_hit(ME, WOLF)
	_heard(["swing_dagger", "hit_stab"])
	_carry(14, 1)
	_hit(ME, WOLF)
	_heard(["swing_heavy", "hit_slash"])
	screen.inventory.slots.erase(Vector2i(0, 14))
	_hit(ME, WOLF)
	_heard(["swing_fist", "hit_fist"])
	_carry(16, 11)
	_creature(901, "mob.wolf", 7.0)
	_hit(ME, 901)
	_heard(["crossbow_shot", "arrow_hit"])


func test_creatures_bite_and_bandits_carry_weapons() -> void:
	_creature(WOLF, "mob.wolf")
	_creature(901, "mob.highwayman")
	_creature(902, "mob.giant", 4.0)
	_hit(WOLF, 901)
	_heard(["hit_claw"], "nothing cuts the air", ["wolf_attack", "highwayman_hurt"])
	_hit(901, WOLF)
	_heard_blow("swing_dagger", "hit_stab", "highwayman_attack")
	_hit(902, WOLF)
	_heard_blow("swing_heavy", "hit_blunt", "giant_attack")  # from afar, and it throws no arrows


func test_each_body_has_its_material() -> void:
	_creature(901, "mob.giant")
	_creature(902, "mob.wraith")
	_creature(903, "mob.draugr", 1.0, "treant")
	_creature(904, "mob.draugr", 1.0, "dancer")
	for pair in [[901, "hit_stone"], [902, "hit_ghost"], [903, "hit_wood"], [904, "hit_bone"]]:
		_hit(ME, pair[0])
		_heard(["swing", pair[1]], "", ["giant_hurt", "wraith_hurt", "draugr_hurt", "skeleton_hurt"])


func test_a_blow_that_does_not_land_is_one_sound() -> void:
	_creature(WOLF, "mob.wolf")
	_hit(ME, WOLF, {"hit_result": MISS, "amount": 0})
	_heard(["miss"])
	_hit(ME, WOLF, {"hit_result": DODGE, "amount": 0})
	_heard(["dodge"])
	_player(20, 3, 7.0)
	_hit(20, WOLF, {"hit_result": MISS, "amount": 0})
	_heard(["arrow_shot", "arrow_miss"])


func test_a_creature_shouts_in_some_of_its_blows() -> void:
	sounds.chance = randf
	_creature(WOLF, "mob.wolf")
	var shouts := 0
	for i in 60:
		_hit(WOLF, ME)
		shouts += sfx.playing("wolf_attack")
		_quiet()
	assert_between(shouts, 1, 45, "some, not all")


func test_the_players_shout_less_than_the_creatures() -> void:
	sounds.chance = randf
	_creature(WOLF, "mob.wolf")
	_player(20, 1)
	SoundBank.missing.clear()
	for guid: int in [ME, 20]:
		var fields: Dictionary = screen.view.views[guid].fields
		fields["race_id"] = 5
		fields["body_type"] = guid % 2
		var shout := "orc_f_attack" if guid % 2 == 1 else "orc_m_attack"
		var shouts := 0
		for i in 200:
			_hit(guid, WOLF)
			shouts += sfx.playing(shout)
			_quiet()
		assert_between(shouts, 3, 45, shout)
	assert_eq(SoundBank.missing, {}, "a voice without that is not a file that is missing")


func test_every_race_has_its_voices() -> void:
	var races: Array = GameData.races()
	for race: Dictionary in races:
		assert_has(SoundBank.rules()["voice_by_race"], str(int(race["race_id"])))
		for body in 2:
			var voice := UnitVoice.of({"type": Opcodes.ObjectType.OBJECT_PLAYER, "race_id": race["race_id"], "body_type": body}, {})
			for what in ["attack", "hurt", "death"]:
				assert_false(SoundBank.takes("%s_%s" % [voice, what]).is_empty(), "%s_%s" % [voice, what])


func test_an_enemy_with_the_looks_of_a_person_shouts_like_a_bandit() -> void:
	_creature(901, "npc/guard_veil")
	_receive(Opcodes.SMSG_AI_REACTION, {"guid": 901, "reaction": Opcodes.AiReaction.AI_REACTION_AGGRO})
	_heard(["highwayman_alert"])
	_player(20, 1)
	_receive(Opcodes.SMSG_AI_REACTION, {"guid": 20, "reaction": Opcodes.AiReaction.AI_REACTION_AGGRO})
	assert_eq(sfx.playing("highwayman_alert"), 0, "a player is no bandit")


func test_a_body_falls_after_its_last_shout() -> void:
	_creature(WOLF, "mob.wolf")
	_receive(Opcodes.SMSG_UNIT_HEALTH, {"guid": WOLF, "health": 0, "max_health": 40})
	_heard(["wolf_death"])
	_time += 1.0
	sounds.poll()
	_heard(["body_fall"])
	_creature(901, "mob.wraith")
	_receive(Opcodes.SMSG_UNIT_HEALTH, {"guid": 901, "health": 0, "max_health": 40})
	_quiet()
	sounds.poll()
	_heard([], "a ghost weighs nothing")


# --- The spells ----------------------------------------------------------------

func test_the_sound_of_a_class_replaces_that_of_its_school() -> void:
	_creature(WOLF, "mob.wolf")
	_go(ME, PSYCHIC_SCREAM, [WOLF])
	_heard(["priest_scream"])
	_hit(ME, WOLF, {"spell_id": 10100, "amount": 9})
	_go(ME, 10100, [WOLF])
	_heard(["monk_bell"], "the blow says it all", ["wolf_hurt"])
	_receive(Opcodes.SMSG_SPELL_START, {"caster_guid": ME, "spell_id": 3100, "cast_time_ms": 2000})
	_heard(["hunter_aim"])
	_go(ME, 7001, [WOLF])
	_heard(["fire_go"], "the rest, that of its school")
	_go(WOLF, 60017, [ME])
	_heard(["physical_go"], "also those of the creatures")


func test_what_comes_by_itself_is_not_a_cast() -> void:
	_go(ME, 1909, [ME], 0)
	_heard([], "anger comes with each blow we receive")
	_go(ME, 120, [ME], 0)
	_heard(["drink_potion"], "but a potion has its sound")


func test_damage_little_by_little_is_soft() -> void:
	_creature(WOLF, "mob.wolf")
	_aura(WOLF, ROT, {"caster_guid": ME, "flags": 1})
	_quiet()
	_hit(ME, WOLF, {"spell_id": ROT, "school": 5})
	_heard(["dot_poison"])
	_aura(WOLF, FROST_SPIKE, {"slot": 1, "caster_guid": ME, "flags": 1})
	_quiet()
	_hit(ME, WOLF, {"spell_id": FROST_SPIKE, "school": 4})
	_heard(["frost_hit"], "its slow is there, but this is a blow", ["wolf_hurt"])
	_aura(WOLF, 0)
	_hit(ME, WOLF, {"spell_id": ROT, "school": 5})
	_heard(["shadow_hit"], "", ["wolf_hurt"])


func test_a_cast_that_does_not_end_well() -> void:
	var fails := Opcodes.SpellFailReason
	for case in [[fails.SPELL_FAILED_INTERRUPTED, true, ["cast_interrupt"]], [fails.SPELL_FAILED_MOVED, true, ["cast_fail"]],
			[fails.SPELL_FAILED_CANCELLED, true, ["cast_fail"]], [fails.SPELL_FAILED_CASTER_DEAD, true, []],
			[fails.SPELL_FAILED_NO_POWER, false, ["ui_error"]], [fails.SPELL_FAILED_CANCELLED, false, []]]:
		_quiet()
		if case[1]:
			_receive(Opcodes.SMSG_SPELL_START, {"caster_guid": ME, "spell_id": 7001, "cast_time_ms": 2500})
		_receive(Opcodes.SMSG_SPELL_FAILED, {"caster_guid": ME, "spell_id": 7001, "reason": case[0]})
		_heard(case[2], str(fails.find_key(case[0])))


# --- What happens to us --------------------------------------------------------

func test_an_effect_sounds_only_when_it_starts() -> void:
	_aura(ME, FROST_SPIKE, {"flags": 1})
	_heard(["slow"])
	_aura(ME, FROST_SPIKE, {"flags": 1})
	_heard([], "it is the same one, renewed")
	_aura(ME, 8004, {"slot": 1, "flags": 1})
	_heard(["debuff_on"])
	_aura(ME, STOUTNESS, {"slot": 2, "flags": 2})
	_heard(["buff_on"])
	_aura(ME, 1922, {"slot": 3, "flags": 4})
	_heard([], "nobody sees it")
	_aura(ME, 0, {"slot": 2})
	_heard(["aura_off"])
	_aura(WOLF, STOUTNESS, {"flags": 2})
	_heard([], "that is not ours")


func test_what_was_already_there_makes_no_sound() -> void:
	sounds._ready = false
	sounds.states._ready = false
	_aura(ME, 8004, {"flags": 1})
	sounds.set_ready()
	_aura(ME, 8004, {"flags": 1})
	_aura(ME, 60003, {"slot": 1, "flags": 5, "duration_ms": 9000, "remaining_ms": 2000})
	_heard([])


func test_our_own_spells_already_say_it() -> void:
	_aura(ME, WARD, {"caster_guid": ME, "flags": 2})
	_go(ME, WARD, [ME])
	_heard(["priest_ward"])
	_aura(ME, 7003, {"slot": 1, "caster_guid": ME, "flags": 2})
	_heard(["shield_on"], "a shield without a sound of its own")


func test_our_control_is_heard_on_the_enemy() -> void:
	_creature(WOLF, "mob.wolf")
	_aura(WOLF, CHARGE_STUN, {"caster_guid": ME, "flags": 5})
	_heard(["stun"])
	_aura(WOLF, CHARGE_STUN, {"slot": 1, "caster_guid": 77, "flags": 5})
	_heard([], "that of others, no")


func test_a_shield_breaks_or_fades() -> void:
	_aura(ME, WARD, {"flags": 2, "duration_ms": 30000, "remaining_ms": 30000})
	_heard(["shield_on"])
	_aura(ME, 0)
	_heard(["shield_break"])
	_aura(ME, WARD, {"flags": 2, "duration_ms": 30000, "remaining_ms": 30000})
	_time += 30.0
	_quiet()
	_aura(ME, 0)
	_heard(["aura_off"])
	_aura(ME, STEALTH, {"caster_guid": ME, "flags": 2})
	_quiet()
	_aura(ME, 0)
	_heard(["rogue_unstealth"])


func test_a_heal_is_heard_by_its_size() -> void:
	_health(40)
	_quiet()
	_go(20, PRAYER, [ME])
	_health(50)
	_heard(["heal"])
	_go(20, PRAYER, [ME])
	_health(95)
	_heard(["heal_big"])
	_health(97)
	_heard([], "resting is not a heal")
	_aura(ME, RENEW, {"flags": 2})
	_quiet()
	_health(99)
	_heard(["heal_tick"])


func test_the_heart_is_heard_with_little_life() -> void:
	_health(20)
	var beats := 0
	for i in 40:
		_time += 0.1
		sounds.poll()
		beats += int(_started_now("low_health"))
	assert_between(beats, 2, 4, "in four seconds")
	_health(60)
	_quiet()
	sounds.poll()
	_heard([], "healed")
	_health(10)
	_health(0)
	_receive(Opcodes.SMSG_PLAYER_DIED, {})
	_quiet()
	sounds.poll()
	_heard([], "dead")
	_health(10)
	sounds.poll()
	_heard([], "a spirit has no heart")


func test_combat_starts_and_ends() -> void:
	_receive(Opcodes.SMSG_COMBAT_STATE, {"in_combat": 1})
	sounds.poll()
	_heard(["combat_enter", "weapon_draw"])
	_receive(Opcodes.SMSG_COMBAT_STATE, {"in_combat": 1})
	sounds.poll()
	_heard([])
	_receive(Opcodes.SMSG_COMBAT_STATE, {"in_combat": 0})
	sounds.poll()
	_heard(["combat_leave", "weapon_sheathe"])
	_receive(Opcodes.SMSG_COMBAT_STATE, {"in_combat": 1})
	sounds.poll()
	_quiet()
	_receive(Opcodes.SMSG_COMBAT_STATE, {"in_combat": 0})
	_receive(Opcodes.SMSG_PLAYER_DIED, {})
	sounds.poll()
	_heard(["own_death"], "nobody sheathes a sword when dying")


func test_letting_the_soul_go() -> void:
	_receive(Opcodes.SMSG_DEATH_RELEASE_LOC, {})
	_heard(["spirit_release"])


# --- The data ------------------------------------------------------------------

func test_everything_the_data_names_exists() -> void:
	var data := _spell_sounds()
	var asked: Array = data["auras"].keys() + data["dot_schools"].values()
	for id: String in data["spells"]:
		assert_false(SpellState.info(int(id)).is_empty(), "spell " + id)
		for when in data["spells"][id]:
			assert_has(["cast", "go", "hit", "zone", "zone_hit"], when, id)
			asked.append(data["spells"][id][when])
	for group in data["auras"].values():
		asked.append_array([group.get("off", ""), group.get("broken", "")])
		for id in group["spells"]:
			assert_false(SpellState.info(int(id)).is_empty(), "aura %d" % id)
	for list in ["dots", "heals", "heal_ticks"]:
		for id in data[list]:
			assert_false(SpellState.info(int(id)).is_empty(), "%s %d" % [list, id])
	var rules := SoundBank.rules()
	asked.append_array(rules["encounter"].values() + rules["body_hits"].values())
	for weapon in rules["weapons"].values():
		asked.append_array([weapon["swing"], weapon["hit"], weapon.get("shot", "")])
	for sound: String in asked:
		assert_true(sound == "" or not SoundBank.takes(sound).is_empty(), sound)
	for kind in rules["weapon_by_subclass"] + rules["attacks"].values():
		assert_has(rules["weapons"], kind)
	for outfit in CharacterPuppet.data()["outfits"].values() + CharacterPuppet.data()["classes"].values():
		assert_has(rules["weapons"], outfit.get("weapon", "fist"), "what is drawn")
	for body in rules["bodies"]["art"].values() + rules["bodies"]["family"].values() + rules["bodies"]["class"].values():
		assert_true(body == "flesh" or rules["body_hits"].has(body), body)


## The lists of effects are a copy of what the server does with each spell.
func test_the_lists_follow_the_spells_of_the_server() -> void:
	var data := _spell_sounds()
	var group_of := {"STUN": "stun", "INCAPACITATE": "stun", "ROOT": "root", "SILENCE": "silence", "FEAR": "fear", "SLEEP": "sleep",
		"STEALTH": "rogue_stealth", "INVISIBILITY": "rogue_stealth"}
	var dots := {}
	var heals := {}
	var seen := 0
	var folder := ProjectSettings.globalize_path("res://").path_join(SERVER_SPELLS).simplify_path()
	for file in DirAccess.get_files_at(folder):
		var read: Variant = JSON.parse_string(FileAccess.get_file_as_string(folder.path_join(file)))
		for spell: Dictionary in (read["spells"] if read is Dictionary else read):
			seen += 1
			var id := float(spell["spell_id"])
			for effect: Dictionary in spell["effects"]:
				var aura: String = effect.get("aura", "")
				if group_of.has(aura):
					assert_has(data["auras"][group_of[aura]]["spells"], id, aura)
				if aura == "PERIODIC_LEECH" or (aura == "PERIODIC_DAMAGE" and effect["period_ms"] >= 2000):
					dots[id] = true
				if effect["type"] == "HEAL":
					heals[id] = true
	assert_gt(seen, 500)
	assert_eq(_sorted(data["dots"]), _sorted(dots.keys()))
	assert_eq(_sorted(data["heals"]), _sorted(heals.keys()))


# --- Tools ---------------------------------------------------------------------

func _spell_sounds() -> Dictionary:
	return JSON.parse_string(FileAccess.get_file_as_string(SPELL_SOUNDS))


func _sorted(list: Array) -> Array:
	var copy := list.duplicate()
	copy.sort()
	return copy


func _creature(guid: int, art: String, away: float = 1.0, family: String = "") -> void:
	var entry := 990000 + guid
	var me: Vector2 = screen.player.position
	screen.creatures.templates[entry] = {"entry": entry, "sprite_key": art, "name": "Bicho", "family": family}
	_receive(Opcodes.SMSG_OBJECT_CREATE, WorldSession.creature(guid, entry, me.x + away, me.y))
	_receive(Opcodes.SMSG_UNIT_HEALTH, {"guid": guid, "health": 40, "max_health": 40})


func _player(guid: int, class_id: int, away: float = 1.0) -> void:
	var me: Vector2 = screen.player.position
	var fields := WorldSession.creature(guid, 0, me.x + away, me.y)
	fields.merge({"type": Opcodes.ObjectType.OBJECT_PLAYER, "race_id": 1, "class_id": class_id}, true)
	_receive(Opcodes.SMSG_OBJECT_CREATE, fields)


## A weapon of a kind (09-objetos.md) in a slot of our equipment.
func _carry(slot: int, subclass: int) -> void:
	var entry := 880000 + subclass
	screen.inventory.templates[entry] = {"entry": entry, "found": 1, "item_class": 2, "item_subclass": subclass}
	screen.inventory.slots[Vector2i(0, slot)] = {"container": 0, "slot": slot, "item_guid": 5, "item_id": entry, "count": 1}


func _hit(attacker: int, victim: int, more: Dictionary = {}) -> void:
	_quiet()
	var f := {"attacker_guid": attacker, "victim_guid": victim, "amount": 5, "hit_result": Opcodes.AttackHitResult.HIT_NORMAL}
	f.merge(more, true)
	_receive(Opcodes.SMSG_DAMAGE_LOG, f)


func _go(caster: int, spell_id: int, targets: Array, cast_id: int = 1) -> void:
	_receive(Opcodes.SMSG_SPELL_GO, {"caster_guid": caster, "spell_id": spell_id, "cast_id": cast_id,
		"targets": targets.map(func(guid: int) -> Dictionary: return {"guid": guid})})


## An aura that somebody else puts; spell 0 takes away the one of the slot.
func _aura(unit: int, spell_id: int, more: Dictionary = {}) -> void:
	var f := {"unit_guid": unit, "spell_id": spell_id, "stacks": 1}
	if spell_id != 0:
		f.merge({"caster_guid": 20, "duration_ms": 10000, "remaining_ms": 10000})
	f.merge(more, true)
	_receive(Opcodes.SMSG_AURA_UPDATE, f)


func _health(health: int) -> void:
	_receive(Opcodes.SMSG_UNIT_HEALTH, {"guid": ME, "health": health, "max_health": 100})


## The blow of a creature: either it shouts or its weapon cuts the air.
func _heard_blow(swing: String, blow: String, shout: String) -> void:
	assert_eq(sfx.playing(blow), 1, blow)
	assert_eq(sfx.playing(swing) + sfx.playing(shout), 1, "%s or %s" % [swing, shout])
	_quiet()


## Exactly these sounds since the last time; [param maybe], those of chance.
func _heard(expected: Array, why: String = "", maybe: Array = []) -> void:
	var names := {}
	for v in sfx.world_voices + sfx.interface_voices:
		if not v.is_free(_time) and not maybe.has(v.sound):
			names[v.sound] = true
	assert_eq(_sorted(names.keys()), _sorted(expected), why)
	_quiet()


func _started_now(sound: String) -> bool:
	return (sfx.world_voices + sfx.interface_voices).any(func(v: SfxPlayer.Voice) -> bool: return v.sound == sound and v.started == _time)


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
