class_name UnitState
extends RefCounted
## What the client knows about the units it sees (health, power, level) and
## about our own character (experience, stats). Filled only from server
## messages; the HUD frames listen to its signals.

signal unit_changed(guid: int)
signal xp_changed
signal stats_changed
signal leveled_up(new_level: int)
signal xp_gained(amount: int, source: int)

var units := {}  # guid -> {name, level, faction, type, health, health_max, power_type, power, power_max}
var level := 1
var xp := 0
var xp_to_next := 1
var rest_xp := 0
var stats := {}

var _dispatcher := PacketDispatcher.new()


func _init(world: Transport) -> void:
	_dispatcher.state = Opcodes.STATE_IN_WORLD
	_dispatcher.register(Opcodes.SMSG_HEALTH_UPDATE, _on_health)
	_dispatcher.register(Opcodes.SMSG_POWER_UPDATE, _on_power)
	_dispatcher.register(Opcodes.SMSG_XP_STATE, _on_xp_state)
	_dispatcher.register(Opcodes.SMSG_XP_GAINED, func(f: Dictionary) -> void: xp_gained.emit(f["amount"], f["source"]))
	_dispatcher.register(Opcodes.SMSG_LEVELUP_INFO, func(f: Dictionary) -> void: leveled_up.emit(f["new_level"]))
	_dispatcher.register(Opcodes.SMSG_STATS_UPDATE, _on_stats)
	world.packet_received.connect(_dispatcher.dispatch)


func dispatch(opcode: int, payload: PackedByteArray) -> void:
	_dispatcher.dispatch(opcode, payload)


func add_unit(fields: Dictionary) -> void:
	units[fields["guid"]] = {"name": fields["name"], "level": fields["level"], "faction": fields["faction"],
		"type": fields["type"], "health": 1, "health_max": 1, "power_type": -1, "power": 0, "power_max": 0}
	unit_changed.emit(fields["guid"])


func remove_unit(guid: int) -> void:
	units.erase(guid)
	unit_changed.emit(guid)


func unit(guid: int) -> Dictionary:
	return units.get(guid, {})


func _on_health(f: Dictionary) -> void:
	if units.has(f["guid"]):
		units[f["guid"]]["health"] = f["current"]
		units[f["guid"]]["health_max"] = maxi(1, f["max"])
		unit_changed.emit(f["guid"])


func _on_power(f: Dictionary) -> void:
	if units.has(f["guid"]):
		units[f["guid"]]["power_type"] = f["power_type"]
		units[f["guid"]]["power"] = f["current"]
		units[f["guid"]]["power_max"] = maxi(1, f["max"])
		unit_changed.emit(f["guid"])


func _on_xp_state(f: Dictionary) -> void:
	level = f["level"]
	xp = f["xp"]
	xp_to_next = maxi(1, f["xp_to_next"])
	rest_xp = f["rest_xp"]
	xp_changed.emit()


func _on_stats(f: Dictionary) -> void:
	stats = f
	stats_changed.emit()
