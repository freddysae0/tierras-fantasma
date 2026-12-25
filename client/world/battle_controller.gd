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
signal honor_updated(fields: Dictionary)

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
	_dispatcher.register(Opcodes.SMSG_BATTLE_CHRONICLE, func(f: Dictionary) -> void:
		if f["found"] == 1:
			chronicle_received.emit(f["battle_id"], f["text"]))
	_dispatcher.register(Opcodes.SMSG_HONOR_UPDATE, func(f: Dictionary) -> void: honor_updated.emit(f))
	_dispatcher.listen(world)


## Leaving the world: stops listening to the server.
func close() -> void:
	_dispatcher.close()


func refresh() -> void:
	world.send_fields(Opcodes.CMSG_BATTLE_STATE_QUERY, {})


## druid_mode: BATTLE_MODE_NONE except for druids, who say attack or defence (R8).
func choose(brecha_id: int, side: int, druid_mode: int = Opcodes.BattleDruidMode.BATTLE_MODE_NONE) -> void:
	world.send_fields(Opcodes.CMSG_BATTLE_CHOOSE, {"brecha_id": brecha_id, "side": side, "druid_mode": druid_mode, "supplies": []})


func cancel() -> void:
	world.send_fields(Opcodes.CMSG_BATTLE_CANCEL_CHOICE, {})


## battle_id 0 = the last battle.
func ask_chronicle(battle_id: int) -> void:
	world.send_fields(Opcodes.CMSG_BATTLE_CHRONICLE, {"battle_id": battle_id})


func has_choice() -> bool:
	return not state.is_empty() and state["choice_brecha_id"] != 0


## Seconds to the bell now. The server says to count from bell_at_utc, never
## from the local clock alone: the offset between the server's UTC and ours
## is measured when the state arrives (bell_at_utc - seconds_left = server now).
func seconds_left() -> int:
	if state.is_empty():
		return 0
	var server_now_at_arrival: int = state["bell_at_utc"] - state["seconds_left"]
	var elapsed := (Time.get_ticks_msec() - _received_at_msec) / 1000
	return maxi(0, state["bell_at_utc"] - (server_now_at_arrival + elapsed))


static func format_countdown(seconds: int) -> String:
	return "%d:%02d:%02d" % [seconds / 3600, (seconds / 60) % 60, seconds % 60]


func is_open() -> bool:
	return not state.is_empty() and state["status"] == Opcodes.BattleStatus.BATTLE_OPEN


## From the bell until the result is out.
func is_ringing() -> bool:
	return not state.is_empty() and state["status"] != Opcodes.BattleStatus.BATTLE_OPEN and seconds_left() == 0


func _on_state(f: Dictionary) -> void:
	state = f
	_received_at_msec = Time.get_ticks_msec()
	state_changed.emit()


func _on_choice(f: Dictionary) -> void:
	var result: int = f["result"]
	var ok := result == Opcodes.BattleChoiceResult.BATTLE_CHOICE_OK or result == Opcodes.BattleChoiceResult.BATTLE_CHOICE_CANCELLED
	if ok and not state.is_empty():
		state["choice_brecha_id"] = f["brecha_id"]  # 0 = no choice
		state["choice_side"] = f["side"]
		state_changed.emit()
	var key: String = "BATTLE_CHOICE_SAVED" if result == Opcodes.BattleChoiceResult.BATTLE_CHOICE_OK and f["brecha_id"] != 0 \
		else Opcodes.BattleChoiceResult.find_key(result)
	if result == Opcodes.BattleChoiceResult.BATTLE_CHOICE_CANCELLED or (ok and f["brecha_id"] == 0):
		key = "BATTLE_CHOICE_CANCELLED"
	choice_result.emit(key, not ok)
