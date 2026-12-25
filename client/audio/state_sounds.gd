class_name StateSounds
extends RefCounted
## What happens to us, in sounds: the effects that start and end, the
## heals, the heart when there is little life left, our death. Of the others,
## only the control that we put on them and their heals. An effect sounds when
## it starts, never when it is renewed.

const HEAL_WAIT := 1.0  # seconds from a heal to the life it gives
const ENDED_EARLY := 0.3  # seconds
const NEGATIVE := 1  # flags of SMSG_AURA_UPDATE
const HIDDEN := 4

var view: WorldView
var sfx: SfxPlayer
var my_guid := 0
var dead := false

var _dispatcher := PacketDispatcher.new()
var _ready := false
var _auras := {}  # guid -> {slot -> [spell_id, second when it ends, flags]}
var _health := {}  # guid -> the last we knew
var _healed := {}  # guid -> [second, whether the heal came by itself]
var _life := 1.0  # ours, 0 to 1
var _next_beat := 0.0


func _init(world: Transport, world_view: WorldView, player: SfxPlayer, own_guid: int) -> void:
	view = world_view
	sfx = player
	my_guid = own_guid
	_dispatcher.state = Opcodes.STATE_IN_WORLD
	_dispatcher.register(Opcodes.SMSG_AURA_UPDATE, _on_aura)
	_dispatcher.register(Opcodes.SMSG_UNIT_HEALTH, _on_health)
	_dispatcher.register(Opcodes.SMSG_SPELL_GO, func(f: Dictionary) -> void:
		if SpellSounds.is_in("heals", f["spell_id"]):
			for target in f["targets"]:
				_healed[target["guid"]] = [_now(), SpellSounds.is_by_itself(f, view.views.get(f["caster_guid"]))])
	_dispatcher.register(Opcodes.SMSG_OBJECT_DESTROY, func(f: Dictionary) -> void:
		for known: Dictionary in [_auras, _health, _healed]:
			known.erase(f["guid"]))
	_dispatcher.register(Opcodes.SMSG_PLAYER_DIED, func(_f: Dictionary) -> void:
		dead = true
		_ours("own_death"))
	_dispatcher.register(Opcodes.SMSG_DEATH_RELEASE_LOC, func(_f: Dictionary) -> void:
		dead = true
		_ours("spirit_release"))
	_dispatcher.register(Opcodes.SMSG_RESURRECTED, func(_f: Dictionary) -> void:
		dead = false
		_ours("resurrect"))
	_dispatcher.listen(world)


func close() -> void:
	_dispatcher.close()


func set_ready() -> void:
	_ready = true


## Every frame: the heart.
func poll() -> void:
	var heart: Dictionary = SoundBank.rules()["heartbeat"]
	var me: EntityView = view.views.get(my_guid)
	if dead or _life <= 0.0 or _life >= heart["below"] or _now() < _next_beat or me == null or me.ghost:
		return
	_next_beat = _now() + heart["every_ms"] / 1000.0
	_ours("low_health")


func has_aura(guid: int, spell_id: int) -> bool:
	return _auras.get(guid, {}).values().any(func(a: Array) -> bool: return a[0] == spell_id)


func _on_aura(f: Dictionary) -> void:
	var unit: Dictionary = _auras.get_or_add(f["unit_guid"], {})
	var before: Array = unit.get(f["slot"], [0, 0.0, 0])
	if f["spell_id"] == 0:
		unit.erase(f["slot"])
		if before[0] != 0 and f["unit_guid"] == my_guid and not dead:
			_ends(before)
		return
	unit[f["slot"]] = [f["spell_id"], _now() + f["remaining_ms"] / 1000.0 if f["duration_ms"] > 0 else INF, f["flags"]]
	# One that we see for the first time but has been there for a while is not new.
	if before[0] != f["spell_id"] and f["duration_ms"] - f["remaining_ms"] < 500:
		_starts(f)


func _starts(f: Dictionary) -> void:
	var own := SpellSounds.aura(f["spell_id"])
	var from_us: bool = f["caster_guid"] == my_guid
	if from_us and not SpellSounds.of(f["spell_id"]).is_empty():
		return  # casting it has already said it
	if f["unit_guid"] != my_guid:
		if from_us and own[1].get("on_others", false):
			_by_unit(own[0], f["unit_guid"])
	elif own[0] != "":
		_ours(own[0])
	elif f["flags"] & HIDDEN == 0 and not from_us:
		_ours("debuff_on" if f["flags"] & NEGATIVE else "buff_on")


func _ends(aura: Array) -> void:
	var how: Dictionary = SpellSounds.aura(aura[0])[1]
	if how.has("off"):
		_ours(how["off"])
	elif how.has("broken") and _now() < aura[1] - ENDED_EARLY:
		_ours(how["broken"])
	elif aura[2] & HIDDEN == 0:
		_ours("aura_off")


## The server does not say who heals how much: a heal is what the life of
## somebody rises just after the spell.
func _on_health(f: Dictionary) -> void:
	var guid: int = f["guid"]
	if f["max_health"] <= 0:
		return
	var gained: float = float(f["health"] - _health.get(guid, f["health"])) / f["max_health"]
	_health[guid] = f["health"]
	if guid == my_guid:
		_life = float(f["health"]) / f["max_health"]
	if gained <= 0.0:
		return
	var heal: Array = _healed.get(guid, [-INF, false])
	_healed.erase(guid)
	var healed: bool = _now() - heal[0] <= HEAL_WAIT
	if healed and gained >= SoundBank.rules()["big_heal"]:
		_by_unit("heal_big", guid)
	elif healed and not heal[1]:
		_by_unit("heal", guid)
	elif guid == my_guid and (healed or _heals_little_by_little()):
		_ours("heal_tick")


func _heals_little_by_little() -> bool:
	return _auras.get(my_guid, {}).values().any(func(a: Array) -> bool: return SpellSounds.is_in("heal_ticks", a[0]))


func _now() -> float:
	return sfx.now.call()


func _by_unit(sound: String, guid: int) -> void:
	var e: EntityView = view.views.get(guid)
	if _ready and e != null:
		sfx.play(sound, e.position)


func _ours(sound: String) -> void:
	if _ready:
		sfx.play(sound)
