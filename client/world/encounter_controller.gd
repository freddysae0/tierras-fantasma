class_name EncounterController
extends RefCounted
## The fight against a boss with a script (08, SMSG_ENCOUNTER): which one, its
## phase and how it ends. What the boss says comes as chat from it.

signal changed
signal started(boss_guid: int)
signal phase_changed(phase: int)
signal boss_defeated(boss_guid: int, template_id: int)
signal reset

## {boss_guid, template_id, phase, started_msec}; {} out of a fight with a boss.
var fight := {}
var _dispatcher := PacketDispatcher.new()


func _init(world: Transport) -> void:
	_dispatcher.state = Opcodes.STATE_IN_WORLD
	_dispatcher.register(Opcodes.SMSG_ENCOUNTER, _on_encounter)
	_dispatcher.listen(world)


## Leaving the world: stops listening to the server.
func close() -> void:
	_dispatcher.close()


func is_boss(guid: int) -> bool:
	return guid != 0 and fight.get("boss_guid", 0) == guid


func seconds() -> int:
	return 0 if fight.is_empty() else (Time.get_ticks_msec() - int(fight["started_msec"])) / 1000


## Another map, or our death: the fight goes on without us.
func forget() -> void:
	if not fight.is_empty():
		fight = {}
		changed.emit()


func _on_encounter(f: Dictionary) -> void:
	Log.info("encounter", {"template_id": f["template_id"], "state": Opcodes.EncounterState.find_key(f["state"]), "phase": f["phase"], "elapsed_ms": f["elapsed_ms"]})
	var state: int = f["state"]
	var known: bool = fight.get("boss_guid", 0) == f["boss_guid"]
	if state in [Opcodes.EncounterState.ENCOUNTER_START, Opcodes.EncounterState.ENCOUNTER_PHASE]:
		var phase: int = fight.get("phase", -1) if known else -1
		fight = {"boss_guid": f["boss_guid"], "template_id": f["template_id"], "phase": f["phase"], "started_msec": Time.get_ticks_msec() - f["elapsed_ms"]}
		if not known:
			started.emit(f["boss_guid"])
		elif phase != f["phase"]:
			phase_changed.emit(f["phase"])
	elif known or fight.is_empty():
		fight = {}
		if state == Opcodes.EncounterState.ENCOUNTER_WON:
			boss_defeated.emit(f["boss_guid"], f["template_id"])
		else:
			reset.emit()
	changed.emit()
