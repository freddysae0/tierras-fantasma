class_name UnitState
extends RefCounted
## What the client knows about the units it sees (health, power, level) and
## about our own character (experience, stats). Filled only from server
## messages; the HUD frames listen to its signals.

signal unit_changed(guid: int)
signal xp_changed
signal stats_changed
signal leveled_up(new_level: int)
## The same, with everything the new level brings (SMSG_LEVELUP_INFO).
signal level_gained(fields: Dictionary)
signal xp_gained(amount: int, source: int)

## power_type values of the server (03): 0 none, 1 mana, 2 rage, 3 energy, 4 focus.
const POWER_NONE := 0
var units := {}  # guid -> {name, level, faction, relation, type, health, health_max, power_type, power, power_max}
var my_guid := 0
var level := 1
var xp := 0
var xp_to_next := 1
var rest_xp := 0
var stats := {}

var _dispatcher := PacketDispatcher.new()


func _init(world: Transport) -> void:
	_dispatcher.state = Opcodes.STATE_IN_WORLD
	_dispatcher.register(Opcodes.SMSG_UNIT_HEALTH, _on_unit_health)
	_dispatcher.register(Opcodes.SMSG_XP_STATE, _on_xp_state)
	_dispatcher.register(Opcodes.SMSG_XP_GAINED, func(f: Dictionary) -> void:
		xp = f["xp"]
		rest_xp = f["rest_xp"]
		xp_changed.emit()
		xp_gained.emit(f["amount"], f["source"]))
	_dispatcher.register(Opcodes.SMSG_LEVELUP_INFO, func(f: Dictionary) -> void:
		leveled_up.emit(f["new_level"])
		level_gained.emit(f))
	_dispatcher.register(Opcodes.SMSG_LEVELUP_VISUAL, func(f: Dictionary) -> void: _set_level(f["guid"], f["new_level"]))
	_dispatcher.register(Opcodes.SMSG_UNIT_STATS, _on_stats)
	_dispatcher.listen(world)


## Leaving the world: stops listening to the server.
func close() -> void:
	_dispatcher.close()


func dispatch(opcode: int, payload: PackedByteArray) -> void:
	_dispatcher.dispatch(opcode, payload)


func add_unit(fields: Dictionary) -> void:
	var race := GameData.race(int(fields.get("race_id", 0)))
	var portrait_path := ""
	if not race.is_empty():
		var body := "female" if fields.get("body_type", 0) == 1 else "male"
		portrait_path = "res://assets/icons/icon.race@%s_%s.png" % [race.code, body]
	units[fields["guid"]] = {"portrait_path": portrait_path, "name": fields["name"], "level": fields["level"], "faction": fields["faction"],
		"relation": UnitRelation.Kind.NONE, "type": fields["type"], "health": 1, "health_max": 1, "power_type": POWER_NONE, "power": 0, "power_max": 0}
	unit_changed.emit(fields["guid"])


## What a unit is to us (UnitRelation).
func set_relation(guid: int, relation: UnitRelation.Kind) -> void:
	if units.has(guid) and units[guid]["relation"] != relation:
		units[guid]["relation"] = relation
		unit_changed.emit(guid)


func remove_unit(guid: int) -> void:
	units.erase(guid)
	unit_changed.emit(guid)


func unit(guid: int) -> Dictionary:
	return units.get(guid, {})


## Health and resource of a unit (03, SMSG_UNIT_HEALTH): ours and the others'.
func _on_unit_health(f: Dictionary) -> void:
	if units.has(f["guid"]):
		var u: Dictionary = units[f["guid"]]
		u["health"] = f["health"]
		u["health_max"] = maxi(1, f["max_health"])
		u["power_type"] = f["power_type"]
		u["power"] = f["power"]
		u["power_max"] = maxi(1, f["max_power"])
		unit_changed.emit(f["guid"])


func _on_xp_state(f: Dictionary) -> void:
	level = f["level"]
	xp = f["xp"]
	xp_to_next = maxi(1, f["xp_to_next"])
	rest_xp = f["rest_xp"]
	_set_level(my_guid, level)
	xp_changed.emit()


func _set_level(guid: int, new_level: int) -> void:
	if units.has(guid) and units[guid]["level"] != new_level:
		units[guid]["level"] = new_level
		unit_changed.emit(guid)


func _on_stats(f: Dictionary) -> void:
	stats = f
	stats_changed.emit()
