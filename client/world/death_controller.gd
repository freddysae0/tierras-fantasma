class_name DeathController
extends RefCounted
## Our own death (07-death): dead -> release the spirit -> ghost walking back
## -> reclaim the corpse (or the spirit healer, or a resurrection from
## another player) -> alive again. The server decides each step; this keeps
## the state for the screen and sends the player's choices.

enum State { ALIVE, DEAD, GHOST }

signal state_changed(state: State)
signal resurrect_offered(caster_guid: int, caster_name: String, expires_in_ms: int)
## Our spirit is at the graveyard.
signal released(position: Vector2, map_id: int)
signal failed(text_key: String)
signal resurrected(position: Vector2, map_id: int)

var world: Transport
var state := State.ALIVE
var auto_release_at_msec := 0
var corpse := {}  # {map_id, x, y, reclaim_at_msec}
var _dispatcher := PacketDispatcher.new()


func _init(world_connection: Transport) -> void:
	world = world_connection
	_dispatcher.state = Opcodes.STATE_IN_WORLD
	_dispatcher.register(Opcodes.SMSG_PLAYER_DIED, func(f: Dictionary) -> void:
		auto_release_at_msec = Time.get_ticks_msec() + f["auto_release_in_ms"]
		_change_state(State.DEAD))
	_dispatcher.register(Opcodes.SMSG_DEATH_RELEASE_LOC, func(f: Dictionary) -> void:
		_change_state(State.GHOST)
		released.emit(Vector2(f["x"], f["y"]), f["map_id"]))
	_dispatcher.register(Opcodes.SMSG_CORPSE_LOCATION, func(f: Dictionary) -> void:
		corpse = {"map_id": f["map_id"], "x": f["x"], "y": f["y"], "reclaim_at_msec": Time.get_ticks_msec() + f["reclaim_in_ms"]}
		# Entering the world as a ghost, this is all the server says.
		_change_state(State.GHOST if state == State.ALIVE else state))
	_dispatcher.register(Opcodes.SMSG_RESURRECT_REQUEST, func(f: Dictionary) -> void:
		resurrect_offered.emit(f["caster_guid"], f["caster_name"], f["expires_in_ms"]))
	_dispatcher.register(Opcodes.SMSG_RESURRECTED, func(f: Dictionary) -> void:
		corpse = {}
		_change_state(State.ALIVE)
		resurrected.emit(Vector2(f["x"], f["y"]), f["map_id"]))
	_dispatcher.register(Opcodes.SMSG_DEATH_ACTION_FAILED, func(f: Dictionary) -> void:
		failed.emit(Opcodes.DeathActionError.find_key(f["error"])))
	_dispatcher.listen(world)


## Leaving the world: stops listening to the server.
func close() -> void:
	_dispatcher.close()


func release_spirit() -> void:
	world.send_fields(Opcodes.CMSG_REPOP_REQUEST, {})


func reclaim_corpse() -> void:
	world.send_fields(Opcodes.CMSG_RECLAIM_CORPSE, {})


func answer_resurrect(caster_guid: int, accept: bool) -> void:
	world.send_fields(Opcodes.CMSG_RESURRECT_RESPONSE, {"caster_guid": caster_guid, "accept": int(accept)})


func spirit_healer(npc_guid: int) -> void:
	world.send_fields(Opcodes.CMSG_SPIRIT_HEALER_ACTIVATE, {"npc_guid": npc_guid})


## Whether the "Reclaim corpse" button can show: a ghost within 3 tiles of
## the corpse, once the reclaim delay has passed (07).
func can_reclaim(position: Vector2) -> bool:
	return state == State.GHOST and not corpse.is_empty() \
		and position.distance_to(Vector2(corpse["x"], corpse["y"])) <= 3.0 \
		and Time.get_ticks_msec() >= corpse["reclaim_at_msec"]


func seconds_to_reclaim() -> int:
	return 0 if corpse.is_empty() else maxi(0, (corpse["reclaim_at_msec"] - Time.get_ticks_msec()) / 1000)


func seconds_to_auto_release() -> int:
	return maxi(0, (auto_release_at_msec - Time.get_ticks_msec()) / 1000)


func _change_state(new_state: State) -> void:
	state = new_state
	state_changed.emit(state)
