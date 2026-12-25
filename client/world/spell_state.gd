class_name SpellState
extends RefCounted
## Spells (06-spells): the spellbook, casting (with its bar), cooldowns and
## the global cooldown, auras on every unit, talents and the class trainer.
## The server decides every cast; the client asks and draws.

signal spellbook_changed
signal cast_started(spell_id: int, cast_time_ms: int)
signal cast_ended(spell_id: int, ok: bool)
## Somebody in sight starts or ends a cast with a bar (also us).
signal unit_cast_changed(unit_guid: int)
signal failed(text_key: String)
## Instead of failed: the server does not let us attack the target.
signal attack_refused(text_key: String)
signal auras_changed(unit_guid: int)
signal cooldowns_changed
signal trainer_opened(fields: Dictionary)
signal trainer_result(text_key: String, ok: bool)
signal talents_changed(fields: Dictionary)

const DATA_PATH := "res://data/spells.json"
static var _data := {}

var world: Transport
var my_guid := 0
var known: Array[int] = []
var cooldown_until := {}  # spell_id -> msec
var gcd_until := 0
var _cooldown_total := {}  # spell_id -> msec, to know how much is left of it
var _gcd_total := 0
var casting := {}  # {spell_id, cast_id, ends_at_msec, total_ms}
var casts := {}  # unit_guid -> the same as casting, for whoever we see
var auras := {}  # unit_guid -> {slot -> fields + "ends_at"}
var talents := {}
var _next_cast := 0
var _dispatcher := PacketDispatcher.new()


static func info(spell_id: int) -> Dictionary:
	if _data.is_empty() and FileAccess.file_exists(DATA_PATH):
		_data = JSON.parse_string(FileAccess.get_file_as_string(DATA_PATH))["spells"]
	return _data.get(str(spell_id), {})


func _init(world_connection: Transport, own_guid: int) -> void:
	world = world_connection
	my_guid = own_guid
	_dispatcher.state = Opcodes.STATE_IN_WORLD
	_dispatcher.register(Opcodes.SMSG_SPELLBOOK, _on_spellbook)
	_dispatcher.register(Opcodes.SMSG_SPELL_START, func(f: Dictionary) -> void:
		casts[f["caster_guid"]] = {"spell_id": f["spell_id"], "cast_id": f["cast_id"], "total_ms": f["cast_time_ms"],
			"ends_at_msec": Time.get_ticks_msec() + f["cast_time_ms"]}
		unit_cast_changed.emit(f["caster_guid"])
		if f["caster_guid"] == my_guid:
			casting = {"spell_id": f["spell_id"], "cast_id": f["cast_id"], "total_ms": f["cast_time_ms"],
				"ends_at_msec": Time.get_ticks_msec() + f["cast_time_ms"]}
			cast_started.emit(f["spell_id"], f["cast_time_ms"]))
	_dispatcher.register(Opcodes.SMSG_SPELL_GO, func(f: Dictionary) -> void:
		_end_cast(f["caster_guid"], f["spell_id"])
		if f["caster_guid"] == my_guid:
			casting = {}
			cast_ended.emit(f["spell_id"], true))
	_dispatcher.register(Opcodes.SMSG_SPELL_FAILED, func(f: Dictionary) -> void:
		_end_cast(f["caster_guid"], f["spell_id"])
		if f["caster_guid"] == my_guid:
			casting = {}
			cast_ended.emit(f["spell_id"], false)
			if f["reason"] == Opcodes.SpellFailReason.SPELL_FAILED_BAD_TARGET and info(f["spell_id"]).get("target_type", "") == "ENEMY":
				attack_refused.emit("SPELL_FAILED_BAD_TARGET")
			elif f["reason"] != Opcodes.SpellFailReason.SPELL_FAILED_CANCELLED:
				failed.emit(Opcodes.SpellFailReason.find_key(f["reason"])))
	_dispatcher.register(Opcodes.SMSG_COOLDOWN, func(f: Dictionary) -> void:
		var now := Time.get_ticks_msec()
		if f["duration_ms"] > 0:
			cooldown_until[f["spell_id"]] = now + f["duration_ms"]
			_cooldown_total[f["spell_id"]] = f["duration_ms"]
		if f["gcd_ms"] > 0:
			gcd_until = now + f["gcd_ms"]
			_gcd_total = f["gcd_ms"]
		cooldowns_changed.emit())
	_dispatcher.register(Opcodes.SMSG_AURA_UPDATE, _on_aura)
	_dispatcher.register(Opcodes.SMSG_TALENTS, func(f: Dictionary) -> void:
		talents = f
		talents_changed.emit(f))
	_dispatcher.register(Opcodes.SMSG_TRAINER_LIST, func(f: Dictionary) -> void: trainer_opened.emit(f))
	_dispatcher.register(Opcodes.SMSG_TRAINER_BUY_RESULT, func(f: Dictionary) -> void:
		trainer_result.emit(Opcodes.TrainerBuyResult.find_key(f["result"]), f["result"] == Opcodes.TrainerBuyResult.TRAINER_BUY_OK))
	_dispatcher.listen(world)


## Leaving the world: stops listening to the server.
func close() -> void:
	_dispatcher.close()


## Spells for the action bar: known, not passive, in the order learnt by level.
func castable() -> Array[int]:
	var list: Array[int] = []
	for id in known:
		var i := info(id)
		if not i.is_empty() and not i["passive"]:
			list.append(id)
	list.sort_custom(func(a: int, b: int) -> bool: return info(a)["level"] < info(b)["level"] or (info(a)["level"] == info(b)["level"] and a < b))
	return list


## Ask to cast: on the selected unit for enemy/friend spells, on ourselves otherwise.
func cast(spell_id: int, target_guid: int) -> void:
	var target_type: String = info(spell_id).get("target_type", "SELF")
	if target_type == "ENEMY" and target_guid == 0:
		failed.emit("SPELL_FAILED_BAD_TARGET")
		return
	_next_cast += 1
	world.send_fields(Opcodes.CMSG_CAST_SPELL, {"cast_id": _next_cast, "spell_id": spell_id,
		"target_guid": target_guid if target_type != "SELF" else 0, "target_x": 0.0, "target_y": 0.0})


func cancel_cast() -> void:
	if not casting.is_empty():
		world.send_fields(Opcodes.CMSG_CANCEL_CAST, {"spell_id": casting["spell_id"]})


func cancel_aura(spell_id: int) -> void:
	world.send_fields(Opcodes.CMSG_CANCEL_AURA, {"spell_id": spell_id})


## 0..1 of the cooldown left (the longer of its own and the GCD), for the slot overlay.
func cooldown_left(spell_id: int) -> float:
	var now := Time.get_ticks_msec()
	return maxf(0.0, maxf(cooldown_until.get(spell_id, 0), gcd_until) - now) / 1000.0


## Seconds of its own cooldown, without the global one.
func own_cooldown_left(spell_id: int) -> float:
	return maxf(0.0, cooldown_until.get(spell_id, 0) - Time.get_ticks_msec()) / 1000.0


## The part of its own cooldown that is left, 0 to 1.
func own_cooldown_ratio(spell_id: int) -> float:
	return clampf(own_cooldown_left(spell_id) * 1000.0 / maxi(1, _cooldown_total.get(spell_id, 1)), 0.0, 1.0)


func gcd_ratio() -> float:
	return clampf(float(gcd_until - Time.get_ticks_msec()) / maxi(1, _gcd_total), 0.0, 1.0)


func cast_progress() -> float:
	return progress_of(casting)


## The cast a unit is on now, or {}. One that never ended (its caster went out
## of sight) stops counting a moment after its time.
func cast_of(unit_guid: int) -> Dictionary:
	var cast: Dictionary = casts.get(unit_guid, {})
	return cast if not cast.is_empty() and Time.get_ticks_msec() < cast["ends_at_msec"] + 500 else {}


## How much of a cast is done, 0 to 1.
static func progress_of(cast: Dictionary) -> float:
	if cast.is_empty() or cast["total_ms"] <= 0:
		return 0.0
	return clampf(1.0 - float(cast["ends_at_msec"] - Time.get_ticks_msec()) / cast["total_ms"], 0.0, 1.0)


## Another spell can be rejected while this one goes on.
func _end_cast(unit_guid: int, spell_id: int) -> void:
	if casts.get(unit_guid, {}).get("spell_id", 0) == spell_id:
		casts.erase(unit_guid)
		unit_cast_changed.emit(unit_guid)


## Visible auras of a unit (hidden ones only for ourselves).
func auras_of(unit_guid: int) -> Array:
	var list := []
	for slot in auras.get(unit_guid, {}):
		var a: Dictionary = auras[unit_guid][slot]
		if a["flags"] & 4 == 0 or unit_guid == my_guid:
			list.append(a)
	return list


func trainer_list(npc_guid: int) -> void:
	world.send_fields(Opcodes.CMSG_TRAINER_LIST, {"npc_guid": npc_guid})


func trainer_buy(npc_guid: int, spell_id: int) -> void:
	world.send_fields(Opcodes.CMSG_TRAINER_BUY_SPELL, {"npc_guid": npc_guid, "spell_id": spell_id})


func learn_talent(row: int, column: int) -> void:
	world.send_fields(Opcodes.CMSG_LEARN_TALENT, {"row": row, "column": column})


func _on_spellbook(f: Dictionary) -> void:
	known.clear()
	for s in f["spells"]:
		known.append(int(s["spell_id"]))
	var now := Time.get_ticks_msec()
	for c in f["cooldowns"]:
		cooldown_until[c["spell_id"]] = now + c["remaining_ms"]
		_cooldown_total[c["spell_id"]] = c["remaining_ms"]  # the server does not say how long it was
	spellbook_changed.emit()


func _on_aura(f: Dictionary) -> void:
	var unit: Dictionary = auras.get(f["unit_guid"], {})
	if f["spell_id"] == 0:
		unit.erase(f["slot"])
	else:
		var a: Dictionary = f.duplicate()
		a["ends_at"] = 0 if f["duration_ms"] == 0 else Time.get_ticks_msec() + f["remaining_ms"]
		unit[f["slot"]] = a
	auras[f["unit_guid"]] = unit
	auras_changed.emit(f["unit_guid"])
