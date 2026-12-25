class_name WorldSounds
extends RefCounted
## Turns what the server says of a fight into sounds: blows, spells, creatures.
## What happens to us is in StateSounds, the bosses in BossSounds and the rest in
## EventSounds. It only listens: it never decides whether something has
## happened. Nothing sounds until set_ready(), so entering the world does not
## play at once everything that was already so.

## A blow from further than this (tiles) comes from an arrow.
const MELEE_RANGE := 3.0
const HURT_ODDS := 0.4
const ATTACK_ODDS := 0.25  # a creature shouts in some of its blows
const PLAYER_ATTACK_ODDS := 0.1  # and a player, us too, in fewer
const FALL_SECONDS := 0.35  # from the last shout to the ground
const OURS := 2  # more priority for what has to do with us

## A boss with a script: starts, changes phase, falls, starts over.
signal encounter(state: int)

var view: WorldView
var creatures: CreatureCache
var sfx: SfxPlayer
var my_guid := 0
var states: StateSounds
var bosses: BossSounds
## With it, our blows sound like the weapon we carry; without it, like the one
## that is drawn.
var inventory: InventoryState
## Who shouts and who does not: the tests decide it.
var chance: Callable = randf

var _dispatcher := PacketDispatcher.new()
var _ready := false
var _alive := {}  # guid -> whether it was, the last we knew
var _casts := {}  # caster guid -> [spell_id, number of its sound]
var _schools := {}  # spell_id -> the school the damage said
var _falling: Array = []  # [second when the body reaches the ground, position]
var _in_combat := false
var _told_combat := false  # the last that was heard


func _init(world: Transport, world_view: WorldView, creature_cache: CreatureCache, player: SfxPlayer, own_guid: int) -> void:
	view = world_view
	creatures = creature_cache
	sfx = player
	my_guid = own_guid
	_dispatcher.state = Opcodes.STATE_IN_WORLD
	states = StateSounds.new(world, view, sfx, my_guid)
	bosses = BossSounds.new(world, view, sfx)
	bosses.encounter.connect(encounter.emit)
	_listen_fight()
	_dispatcher.listen(world)


func close() -> void:
	_dispatcher.close()
	states.close()
	bosses.close()


func set_ready() -> void:
	_ready = true
	states.set_ready()
	bosses.set_ready()


## Every frame: the zones of the bosses, the bodies that reach the ground
## and whether we fight. That one waits for the frame because on dying we also
## leave the combat, and there nobody sheathes the sword.
func poll() -> void:
	bosses.poll()
	while not _falling.is_empty() and _falling[0][0] <= sfx.now.call():
		_at("body_fall", _falling.pop_front()[1])
	if _in_combat != _told_combat:
		_told_combat = _in_combat
		if not states.dead:
			_tell_combat()
	states.poll()


func _tell_combat() -> void:
	_ours("combat_enter" if _in_combat else "combat_leave")
	var me: EntityView = view.views.get(my_guid)
	if me != null and _weapon(me).get("draw", false):
		_ours("weapon_draw" if _in_combat else "weapon_sheathe")


func _listen_fight() -> void:
	_dispatcher.register(Opcodes.SMSG_DAMAGE_LOG, _on_damage)
	_dispatcher.register(Opcodes.SMSG_SPELL_START, func(f: Dictionary) -> void:
		if f["cast_time_ms"] > 0:
			var id := _by_unit(SpellSounds.of(f["spell_id"]).get("cast", spell_school(f["spell_id"]) + "_cast"), f["caster_guid"])
			_casts[f["caster_guid"]] = [f["spell_id"], id])
	_dispatcher.register(Opcodes.SMSG_SPELL_GO, _on_spell_go)
	_dispatcher.register(Opcodes.SMSG_SPELL_FAILED, func(f: Dictionary) -> void:
		var was_casting := _end_cast(f["caster_guid"], f["spell_id"])
		if f["caster_guid"] == my_guid:
			_on_own_failure(f["reason"], was_casting))
	_dispatcher.register(Opcodes.SMSG_COMBAT_STATE, func(f: Dictionary) -> void: _in_combat = f["in_combat"] == 1)
	_dispatcher.register(Opcodes.SMSG_ATTACK_SWING_ERROR, func(_f: Dictionary) -> void: _ours("ui_error"))
	_dispatcher.register(Opcodes.SMSG_UNIT_HEALTH, func(f: Dictionary) -> void:
		if f["max_health"] > 0:
			_set_alive(f["guid"], f["health"] > 0))
	_dispatcher.register(Opcodes.SMSG_UNIT_DIED, func(f: Dictionary) -> void: _set_alive(f["guid"], false))
	_dispatcher.register(Opcodes.SMSG_OBJECT_DESTROY, func(f: Dictionary) -> void: _alive.erase(f["guid"]))
	_dispatcher.register(Opcodes.SMSG_AI_REACTION, func(f: Dictionary) -> void:
		if f["reaction"] == Opcodes.AiReaction.AI_REACTION_AGGRO:
			_voice(f["guid"], "alert", 2))


## "You cannot" is one thing, and a cast that was going well and is cut, another.
func _on_own_failure(reason: int, was_casting: bool) -> void:
	if not was_casting:
		if reason != Opcodes.SpellFailReason.SPELL_FAILED_CANCELLED:
			_ours("ui_error")
	elif reason == Opcodes.SpellFailReason.SPELL_FAILED_INTERRUPTED:
		_ours("cast_interrupt")
	elif reason != Opcodes.SpellFailReason.SPELL_FAILED_CASTER_DEAD:
		_ours("cast_fail")


## The school of a spell: what the damage of another time said, what its data
## say or, if not, what its icon or its class suggest.
func spell_school(spell_id: int) -> String:
	if _schools.has(spell_id):
		return _schools[spell_id]
	var rules := SoundBank.rules()
	var info := SpellState.info(spell_id)
	if info.is_empty():
		return rules["school_unknown"]
	if rules["school_by_name"].has(info.get("school", "")):
		return rules["school_by_name"][info["school"]]
	return rules["school_by_icon"].get(info["icon"], rules["school_by_class"].get(str(int(info["class_id"])), rules["school_unknown"]))


func _on_damage(f: Dictionary) -> void:
	var attacker: EntityView = view.views.get(f["attacker_guid"])
	var victim: EntityView = view.views.get(f["victim_guid"])
	var spell: int = f["spell_id"]
	var schools: Array = SoundBank.rules()["schools"]
	if spell != 0 and f["school"] < schools.size():
		_schools[spell] = schools[f["school"]]
	if victim == null:
		return
	var ours := _has_to_do(f["attacker_guid"], f["victim_guid"])
	if SpellSounds.is_in("dots", spell) and states.has_aura(victim.guid, spell):
		if ours:
			_by_unit(SpellSounds.data()["dot_schools"].get(spell_school(spell), ""), victim.guid)
		return
	var far := attacker != null and attacker.tile_position().distance_to(victim.tile_position()) > MELEE_RANGE
	var weapon := _weapon(attacker, far)
	# A player always has something to shoot with; a creature, only if we see it.
	var shot: String = weapon.get("shot", "arrow_shot" if attacker != null and attacker.fields["type"] == Opcodes.ObjectType.OBJECT_PLAYER else "")
	far = far and shot != ""
	var lands: bool = f["hit_result"] not in [Opcodes.AttackHitResult.HIT_MISS, Opcodes.AttackHitResult.HIT_DODGE]
	var shouted := false
	if spell == 0 and attacker != null:
		if far:
			_by_unit(shot, attacker.guid)
		elif chance.call() < _attack_odds(attacker) and _voice(attacker.guid, "attack"):
			shouted = true
		elif lands:  # the sound of a miss already has its air
			_by_unit(weapon["swing"], attacker.guid)
	var sound := ""
	match f["hit_result"]:
		Opcodes.AttackHitResult.HIT_MISS: sound = "arrow_miss" if far else "miss"
		Opcodes.AttackHitResult.HIT_DODGE: sound = "dodge"
		Opcodes.AttackHitResult.HIT_PARRY: sound = "parry"
		Opcodes.AttackHitResult.HIT_BLOCK: sound = "block"
		_: sound = _blow(f, weapon, far, victim)
	_by_unit(sound, victim.guid, 0 if ours else -1)
	if f["amount"] > 0 and not shouted and sound not in ["parry", "block"] and chance.call() < HURT_ODDS:
		_voice(victim.guid, "hurt")


func _attack_odds(e: EntityView) -> float:
	return PLAYER_ATTACK_ODDS if e.fields["type"] == Opcodes.ObjectType.OBJECT_PLAYER else ATTACK_ODDS


func _blow(f: Dictionary, weapon: Dictionary, far: bool, victim: EntityView) -> String:
	var own := SpellSounds.of(f["spell_id"])
	if own.has("hit"):
		return own["hit"]
	var school: String = spell_school(f["spell_id"]) if f["spell_id"] != 0 else "physical"
	if school != "physical":
		return school + "_hit"
	if f["critical"] == 1 or f["hit_result"] == Opcodes.AttackHitResult.HIT_CRIT:
		return "hit_crit"
	if far:
		return "arrow_hit"
	return UnitBlow.hit(weapon, victim.fields, _template(victim))


## What a unit fights with; claws, if we do not see who it is.
func _weapon(e: EntityView, far: bool = false) -> Dictionary:
	if e == null:
		return SoundBank.rules()["weapons"]["claw"]
	return UnitBlow.weapon_of(e.fields, _template(e), inventory if e.guid == my_guid else null, far)


func _template(e: EntityView) -> Dictionary:
	return creatures.templates.get(e.fields["template_id"], {})


func _on_spell_go(f: Dictionary) -> void:
	_end_cast(f["caster_guid"], f["spell_id"])
	var caster: EntityView = view.views.get(f["caster_guid"])
	if caster == null or SpellSounds.is_by_itself(f, caster):
		return
	var info := SpellState.info(f["spell_id"])
	var bow: bool = info.get("target_type", "") == "ENEMY" and float(info.get("range", 0.0)) > MELEE_RANGE and int(info.get("class_id", 0)) == int(SoundBank.rules()["bow_class"])
	var usual: String = _weapon(caster, true).get("shot", "arrow_shot") if bow else spell_school(f["spell_id"]) + "_go"
	_by_unit(SpellSounds.of(f["spell_id"]).get("go", usual), caster.guid)


## Whether that is what it was casting: another spell can be refused meanwhile.
func _end_cast(caster: int, spell_id: int) -> bool:
	if not _casts.has(caster) or _casts[caster][0] != spell_id:
		return false
	sfx.stop(_casts[caster][1])
	_casts.erase(caster)
	return true


## Someone falls only if we had seen them standing.
func _set_alive(guid: int, alive: bool) -> void:
	if not alive and _alive.get(guid, false) and guid != my_guid:
		_voice(guid, "death", 2)
		var e: EntityView = view.views.get(guid)
		if e != null and UnitVoice.has_steps(UnitVoice.art_of(e.fields, _template(e))):  # a ghost or a crow weigh nothing
			_falling.append([sfx.now.call() + FALL_SECONDS, e.position])
	_alive[guid] = alive


func _has_to_do(a: int, b: int) -> bool:
	return a == my_guid or b == my_guid


## What a creature or a player says. Not all of them say everything: false if
## this one is silent.
func _voice(guid: int, what: String, extra_priority: int = 0) -> bool:
	var e: EntityView = view.views.get(guid)
	if e == null or not _ready:
		return false
	var line := UnitVoice.line(e.fields, _template(e), what)
	return line != "" and sfx.play(line, e.position, 0.0, 1.0, extra_priority) != 0


## Where a unit is. Others sound a bit lower than us.
func _by_unit(sound: String, guid: int, extra_priority: int = 0) -> int:
	var e: EntityView = view.views.get(guid)
	if e == null or not _ready or sound == "":
		return 0
	var ours := guid == my_guid
	return sfx.play(sound, e.position, 0.0 if ours else float(SoundBank.rules()["others_db"]) * 0.5, 1.0, extra_priority + (OURS if ours else 0))


func _at(sound: String, position: Vector2) -> void:
	if _ready and sound != "":
		sfx.play(sound, position)


func _ours(sound: String) -> void:
	if _ready and sound != "":
		sfx.play(sound)
