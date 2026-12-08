class_name BattleController
extends RefCounted
## The battles every 6 hours, from the player's side (18-brechas-y-jcj.md):
## the state of the cycle and the countdown to the bell, choosing a Breach and
## a side (attack or defend), cancelling, the bell warnings, the result and
## the chronicle. The server decides everything; the countdown is computed
## from the bell time it sends (UTC), never from the client's clock alone.

signal state_changed
signal choice_result(text_key: String, is_error: bool)
signal bell_warning(minutes_left: int)
signal result_received(fields: Dictionary)
signal chronicle_received(battle_id: int, text: String)

var world: Transport
var state := {}
var _received_at_msec := 0
var _dispatcher := PacketDispatcher.new()


func _init(world_connection: Transport) -> void:
	world = world_connection
	_dispatcher.state = Opcodes.STATE_IN_WORLD
	_dispatcher.register(Opcodes.SMSG_BATTLE_STATE, _on_state)
	_dispatcher.register(Opcodes.SMSG_BATTLE_CHOICE_RESULT, _on_choice)
	_dispatcher.register(Opcodes.SMSG_BATTLE_BELL_WARNING, func(f: Dictionary) -> void: bell_warning.emit(f["minutes_left"]))
	_dispatcher.register(Opcodes.SMSG_BATTLE_RESULT, func(f: Dictionary) -> void: result_received.emit(f))
	_dispatcher.register(Opcodes.SMSG_BATTLE_CHRONICLE, func(f: Dictionary) -> void: chronicle_received.emit(f["battle_id"], f["text"]))
	world.packet_received.connect(_dispatcher.dispatch)


func refresh() -> void:
	world.send_fields(Opcodes.CMSG_BATTLE_STATE_QUERY, {})


func choose(brecha_id: int, side: int, druid_mode: int = 0) -> void:
	world.send_fields(Opcodes.CMSG_BATTLE_CHOOSE, {"brecha_id": brecha_id, "side": side, "druid_mode": druid_mode, "supplies": []})


func cancel() -> void:
	world.send_fields(Opcodes.CMSG_BATTLE_CANCEL, {})


func ask_chronicle(battle_id: int) -> void:
	world.send_fields(Opcodes.CMSG_BATTLE_CHRONICLE_QUERY, {"battle_id": battle_id})


## Seconds to the bell now: the server's countdown minus the time since it arrived.
func seconds_left() -> int:
	if state.is_empty():
		return 0
	return maxi(0, state["seconds_left"] - (Time.get_ticks_msec() - _received_at_msec) / 1000)


static func format_countdown(seconds: int) -> String:
	return "%d:%02d:%02d" % [seconds / 3600, (seconds / 60) % 60, seconds % 60]


func is_open() -> bool:
	return not state.is_empty() and state["status"] == Opcodes.BattleStatus.BATTLE_OPEN


func _on_state(f: Dictionary) -> void:
	state = f
	_received_at_msec = Time.get_ticks_msec()
	state_changed.emit()


func _on_choice(f: Dictionary) -> void:
	var ok: bool = f["result"] == Opcodes.BattleChoiceResult.CHOICE_OK
	if ok and not state.is_empty():
		state["choice_brecha_id"] = f["brecha_id"]
		state["choice_side"] = f["side"]
		state_changed.emit()
	var key := "BATTLE_CHOICE_SAVED" if ok and f["side"] != Opcodes.BattleSide.SIDE_NONE else \
		("BATTLE_CHOICE_CANCELLED" if ok else "BATTLE_%s" % Opcodes.BattleChoiceResult.find_key(f["result"]))
	choice_result.emit(key, not ok)
