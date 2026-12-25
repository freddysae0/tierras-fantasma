class_name WorldSounds
extends RefCounted
## Turns what the server says into sounds: blows, spells, creatures, loot,
## quests, levels… It only listens: it never decides whether something has
## happened. Nothing sounds until set_ready(), so entering the world does not
## play at once everything that was already so.

## A blow from further than this (tiles) comes from an arrow.
const MELEE_RANGE := 3.0
const HURT_ODDS := 0.4
const OURS := 2  # more priority for what has to do with us

## A boss with a script: starts, changes phase, falls, starts over.
signal encounter(state: int)
signal victory

var view: WorldView
var creatures: CreatureCache
var inventory: InventoryState
var sfx: SfxPlayer
var my_guid := 0

var _dispatcher := PacketDispatcher.new()
var _ready := false
var _alive := {}  # guid -> whether it was, the last we knew
var _casts := {}  # caster guid -> [spell_id, number of its sound]
var _schools := {}  # spell_id -> the school the damage said
var _zones := {}  # zone_id -> [msec when it strikes, position]


func _init(world: Transport, world_view: WorldView, creature_cache: CreatureCache, items: InventoryState, player: SfxPlayer, own_guid: int) -> void:
	view = world_view
	creatures = creature_cache
	inventory = items
	sfx = player
	my_guid = own_guid
	_dispatcher.state = Opcodes.STATE_IN_WORLD
	_listen_fight()
	_listen_rewards()
	_listen_world()
	_dispatcher.listen(world)


func close() -> void:
	_dispatcher.close()


func set_ready() -> void:
	_ready = true


## Every frame: the areas that strike now.
func poll() -> void:
	var now := Time.get_ticks_msec()
	for id in _zones.keys():
		if now >= _zones[id][0]:
			_at("danger_hit", _zones[id][1])
			_zones.erase(id)


func _listen_fight() -> void:
	_dispatcher.register(Opcodes.SMSG_DAMAGE_LOG, _on_damage)
	_dispatcher.register(Opcodes.SMSG_SPELL_START, func(f: Dictionary) -> void:
		if f["cast_time_ms"] > 0:
			var id := _by_unit(spell_school(f["spell_id"]) + "_cast", f["caster_guid"])
			_casts[f["caster_guid"]] = [f["spell_id"], id])
	_dispatcher.register(Opcodes.SMSG_SPELL_GO, _on_spell_go)
	_dispatcher.register(Opcodes.SMSG_SPELL_FAILED, func(f: Dictionary) -> void:
		_end_cast(f["caster_guid"], f["spell_id"])
		if f["caster_guid"] == my_guid and f["reason"] != Opcodes.SpellFailReason.SPELL_FAILED_CANCELLED:
			_ours("ui_error"))
	_dispatcher.register(Opcodes.SMSG_ATTACK_SWING_ERROR, func(_f: Dictionary) -> void: _ours("ui_error"))
	_dispatcher.register(Opcodes.SMSG_UNIT_HEALTH, func(f: Dictionary) -> void:
		if f["max_health"] > 0:
			_set_alive(f["guid"], f["health"] > 0))
	_dispatcher.register(Opcodes.SMSG_UNIT_DIED, func(f: Dictionary) -> void: _set_alive(f["guid"], false))
	_dispatcher.register(Opcodes.SMSG_OBJECT_DESTROY, func(f: Dictionary) -> void: _alive.erase(f["guid"]))
	_dispatcher.register(Opcodes.SMSG_AI_REACTION, func(f: Dictionary) -> void:
		if f["reaction"] == Opcodes.AiReaction.AI_REACTION_AGGRO:
			_voice(f["guid"], "alert", 2))
	_dispatcher.register(Opcodes.SMSG_PLAYER_DIED, func(_f: Dictionary) -> void: _ours("own_death"))
	_dispatcher.register(Opcodes.SMSG_RESURRECTED, func(_f: Dictionary) -> void: _ours("resurrect"))
	_dispatcher.register(Opcodes.SMSG_GROUND_ZONE, func(f: Dictionary) -> void:
		if f["style"] == Opcodes.GroundStyle.GROUND_SAFE:
			return
		var at := Vector2(f["x"], f["y"]) * TerrainData.TILE_PIXELS
		_at("danger", at)
		_zones[f["zone_id"]] = [Time.get_ticks_msec() + int(f["warn_ms"]), at])
	_dispatcher.register(Opcodes.SMSG_GROUND_ZONE_REMOVED, func(f: Dictionary) -> void: _zones.erase(f["zone_id"]))
	_dispatcher.register(Opcodes.SMSG_ENCOUNTER, func(f: Dictionary) -> void:
		if f["state"] == Opcodes.EncounterState.ENCOUNTER_START:
			_ours("boss_start")
		elif f["state"] == Opcodes.EncounterState.ENCOUNTER_PHASE:
			_ours("boss_phase")
		encounter.emit(f["state"]))


func _listen_rewards() -> void:
	_dispatcher.register(Opcodes.SMSG_LOOT_RESPONSE, func(f: Dictionary) -> void:
		if f["result"] == Opcodes.LootResult.LOOT_OK:
			_ours("loot_rare" if f["items"].any(func(i: Dictionary) -> bool: return _is_rare(i["entry"])) else "loot_open"))
	_dispatcher.register(Opcodes.SMSG_LOOT_REMOVED, func(_f: Dictionary) -> void: _ours("loot_item"))
	_dispatcher.register(Opcodes.SMSG_MONEY_UPDATE, func(f: Dictionary) -> void:
		if f["delta"] > 0 and f["delta_negative"] == 0:  # paying is no prize
			_ours("money"))
	_dispatcher.register(Opcodes.SMSG_QUEST_RESULT, func(f: Dictionary) -> void:
		if f["result"] == Opcodes.QuestResult.QUEST_RESULT_ACCEPTED:
			_ours("quest_accept")
		elif f["result"] == Opcodes.QuestResult.QUEST_RESULT_ABANDONED:
			_ours("page")
		else:
			_ours("ui_error"))
	for pair in [[Opcodes.SMSG_QUESTUPDATE_PROGRESS, "quest_progress"], [Opcodes.SMSG_QUESTUPDATE_COMPLETE, "quest_ready"],
			[Opcodes.SMSG_QUESTUPDATE_FAILED, "quest_fail"], [Opcodes.SMSG_QUEST_REWARD, "quest_done"], [Opcodes.SMSG_LEVELUP_INFO, "level_up"]]:
		_dispatcher.register(pair[0], func(_f: Dictionary) -> void: _ours(pair[1]))
	_dispatcher.register(Opcodes.SMSG_LEVELUP_VISUAL, func(f: Dictionary) -> void:
		if f["guid"] != my_guid:
			_by_unit("level_up", f["guid"]))
	_dispatcher.register(Opcodes.SMSG_ACHIEVEMENT_EARNED, func(f: Dictionary) -> void:
		if f["character_guid"] == my_guid:
			_ours("achievement"))
	_dispatcher.register(Opcodes.SMSG_GATHER_START, func(f: Dictionary) -> void:
		var node: EntityView = view.views.get(f["node_guid"])
		if node != null:
			_at("gather_" + ("herb" if is_plant(node.fields) else "ore"), node.position))
	_dispatcher.register(Opcodes.SMSG_CRAFT_START, func(_f: Dictionary) -> void: _ours("craft"))


func _listen_world() -> void:
	_dispatcher.register(Opcodes.SMSG_MESSAGECHAT, func(f: Dictionary) -> void:
		if f["chat_type"] == Opcodes.ChatMsgType.CHAT_MSG_WHISPER:
			_ours("ui_message"))
	_dispatcher.register(Opcodes.SMSG_NEW_MAIL, func(_f: Dictionary) -> void: _ours("ui_message"))
	_dispatcher.register(Opcodes.SMSG_TELEPORT, func(f: Dictionary) -> void:
		_zones.clear()
		_ours("door_heavy" if f["map_id"] != view.map_id else "teleport"))
	_dispatcher.register(Opcodes.SMSG_TAXI_RESULT, func(f: Dictionary) -> void:
		if f["result"] == Opcodes.TaxiResult.TAXI_OK:
			_ours("gallop"))
	_dispatcher.register(Opcodes.SMSG_BATTLE_BELL_WARNING, func(_f: Dictionary) -> void: _ours("bell_big"))
	_dispatcher.register(Opcodes.SMSG_BATTLE_RESULT, func(f: Dictionary) -> void:
		if f["participated"] == 1 and f["won"] == 1:
			if _ready:
				victory.emit()
		else:
			_ours("bell_big"))


## The school of a spell: what the damage of another time said and, if not,
## what its icon or its class suggest (the messages of casting do not say it).
func spell_school(spell_id: int) -> String:
	if _schools.has(spell_id):
		return _schools[spell_id]
	var rules := SoundBank.rules()
	var info := SpellState.info(spell_id)
	if info.is_empty():
		return rules["school_unknown"]
	return rules["school_by_icon"].get(info["icon"], rules["school_by_class"].get(str(int(info["class_id"])), rules["school_unknown"]))


static func is_plant(node_fields: Dictionary) -> bool:
	var art := NodeSprite.art_for(node_fields["template_id"], node_fields["name"])
	return art.begins_with("node.herb") or art in ["node.cotton", "node.mushroom_ring"]


func _on_damage(f: Dictionary) -> void:
	var attacker: EntityView = view.views.get(f["attacker_guid"])
	var victim: EntityView = view.views.get(f["victim_guid"])
	var spell: int = f["spell_id"]
	var schools: Array = SoundBank.rules()["schools"]
	if spell != 0 and f["school"] < schools.size():
		_schools[spell] = schools[f["school"]]
	if victim == null:
		return
	var far := attacker != null and attacker.tile_position().distance_to(victim.tile_position()) > MELEE_RANGE
	if spell == 0 and attacker != null:
		_by_unit("arrow_shot" if far else "swing", attacker.guid)
	var sound := ""
	match f["hit_result"]:
		Opcodes.AttackHitResult.HIT_MISS, Opcodes.AttackHitResult.HIT_DODGE: pass
		Opcodes.AttackHitResult.HIT_PARRY: sound = "parry"
		Opcodes.AttackHitResult.HIT_BLOCK: sound = "block"
		_: sound = _blow(f, far, victim)
	if sound == "":
		return
	var extra := 0 if _has_to_do(f["attacker_guid"], f["victim_guid"]) else -1
	_by_unit(sound, victim.guid, extra)
	if f["amount"] > 0 and sound not in ["parry", "block"] and randf() < HURT_ODDS:
		_voice(victim.guid, "hurt")


func _blow(f: Dictionary, far: bool, victim: EntityView) -> String:
	var school: String = spell_school(f["spell_id"]) if f["spell_id"] != 0 else "physical"
	if school != "physical":
		return school + "_hit"
	if f["critical"] == 1 or f["hit_result"] == Opcodes.AttackHitResult.HIT_CRIT:
		return "hit_crit"
	if far:
		return "arrow_hit"
	if f["spell_id"] != 0:
		return "hit_blunt"
	return "hit_armor" if victim.fields["type"] in [Opcodes.ObjectType.OBJECT_PLAYER, Opcodes.ObjectType.OBJECT_NPC] else "hit_flesh"


func _on_spell_go(f: Dictionary) -> void:
	_end_cast(f["caster_guid"], f["spell_id"])
	var info := SpellState.info(f["spell_id"])
	var school := spell_school(f["spell_id"])
	var bow: bool = info.get("target_type", "") == "ENEMY" and float(info.get("range", 0.0)) > MELEE_RANGE and int(info.get("class_id", 0)) == int(SoundBank.rules()["bow_class"])
	_by_unit("arrow_shot" if bow else school + "_go", f["caster_guid"])
	if info.get("target_type", "") in ["ALLY", "DEAD_ALLY"]:
		for target in f["targets"]:
			_by_unit("heal", target["guid"])


func _end_cast(caster: int, spell_id: int) -> void:
	if _casts.has(caster) and _casts[caster][0] == spell_id:
		sfx.stop(_casts[caster][1])
		_casts.erase(caster)


## Someone falls only if we had seen them standing.
func _set_alive(guid: int, alive: bool) -> void:
	if not alive and _alive.get(guid, false) and guid != my_guid:
		_voice(guid, "death", 2)
	_alive[guid] = alive


func _is_rare(entry: int) -> bool:
	return int(inventory.templates.get(entry, {}).get("quality", 0)) >= 3


func _has_to_do(a: int, b: int) -> bool:
	return a == my_guid or b == my_guid


## What a creature or a player says.
func _voice(guid: int, what: String, extra_priority: int = 0) -> void:
	var e: EntityView = view.views.get(guid)
	if e == null or not _ready:
		return
	var voice := UnitVoice.of(e.fields, creatures.templates.get(e.fields["template_id"], {}))
	if voice[0] != "":
		sfx.play("%s_%s" % [voice[0], what], e.position, 0.0, voice[1], extra_priority)


## Where a unit is. Others sound a bit lower than us.
func _by_unit(sound: String, guid: int, extra_priority: int = 0) -> int:
	var e: EntityView = view.views.get(guid)
	if e == null or not _ready:
		return 0
	var ours := guid == my_guid
	return sfx.play(sound, e.position, 0.0 if ours else float(SoundBank.rules()["others_db"]) * 0.5, 1.0, extra_priority + (OURS if ours else 0))


func _at(sound: String, position: Vector2) -> void:
	if _ready:
		sfx.play(sound, position)


func _ours(sound: String) -> void:
	if _ready:
		sfx.play(sound)
