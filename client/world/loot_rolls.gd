class_name LootRolls
extends RefCounted
## The rolls for the loot of the group (12, need before greed): which ones
## wait for our answer and what the server says about each. The server decides
## everything; a roll without an answer from us goes away when its time is over.

signal changed
## What there is to tell. [param what]: "choice", "number", "won" or "passed".
## [param f] has the fields of the message, and the entry and the count of the
## roll (0 if it began before we came).
signal told(what: String, f: Dictionary)

var world: Transport
## roll_id -> the fields of SMSG_LOOT_START_ROLL, with "until" (ms of now())
## and "answered". Kept until the result, which does not say the object.
var rolls := {}
var now := Time.get_ticks_msec
var _dispatcher := PacketDispatcher.new()


func _init(world_connection: Transport) -> void:
	world = world_connection
	_dispatcher.state = Opcodes.STATE_IN_WORLD
	_dispatcher.register(Opcodes.SMSG_LOOT_START_ROLL, _on_start)
	_dispatcher.register(Opcodes.SMSG_LOOT_ROLL, func(f: Dictionary) -> void: _tell("number" if f["number"] > 0 else "choice", f))
	_dispatcher.register(Opcodes.SMSG_LOOT_ROLL_WON, _on_result.bind("won"))
	_dispatcher.register(Opcodes.SMSG_LOOT_ALL_PASSED, _on_result.bind("passed"))
	_dispatcher.listen(world)


## Leaving the world: stops listening to the server.
func close() -> void:
	_dispatcher.close()


## Those that wait for our answer, the oldest first.
func waiting() -> Array:
	return rolls.values().filter(func(r: Dictionary) -> bool: return not r["answered"])


func seconds_left(roll: Dictionary) -> int:
	return maxi(0, ceili((roll["until"] - now.call()) / 1000.0))


func choose(roll_id: int, choice: int) -> void:
	var roll: Dictionary = rolls.get(roll_id, {})
	if roll.is_empty() or roll["answered"] or (choice == Opcodes.LootRollChoice.LOOT_ROLL_NEED and roll["can_need"] == 0):
		return
	roll["answered"] = true
	world.send_fields(Opcodes.CMSG_LOOT_ROLL, {"roll_id": roll_id, "choice": choice})
	changed.emit()


## Every frame: nobody may answer any more those whose time is over.
func poll() -> void:
	var late := waiting().filter(func(r: Dictionary) -> bool: return now.call() >= r["until"])
	for roll: Dictionary in late:
		roll["answered"] = true
	if not late.is_empty():
		changed.emit()


## It comes again on coming back: the same roll, with the time that is left.
func _on_start(f: Dictionary) -> void:
	var roll := f.duplicate()
	roll["until"] = now.call() + f["timeout_ms"]
	roll["answered"] = false
	rolls[f["roll_id"]] = roll
	changed.emit()


func _on_result(f: Dictionary, what: String) -> void:
	_tell(what, f)
	if rolls.erase(f["roll_id"]):
		changed.emit()


func _tell(what: String, f: Dictionary) -> void:
	var roll: Dictionary = rolls.get(f["roll_id"], {})
	told.emit(what, f.merged({"entry": roll.get("entry", 0), "count": roll.get("count", 1)}))
