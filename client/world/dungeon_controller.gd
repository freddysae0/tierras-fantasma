class_name DungeonController
extends RefCounted
## Dungeons (25): the offer to go in at the entrance, the copy we are in with
## its bosses, leaving and resetting. The server moves us (SMSG_TELEPORT).

signal offered(offer: Dictionary)
signal offer_ended
signal state_changed(state: Dictionary)
signal result(text_key: String, ok: bool)

var world: Transport
var offer := {}  # SMSG_DUNGEON_OFFER; {} away from any entrance
var state := {}  # SMSG_DUNGEON_STATE; {} out of a dungeon
var _dispatcher := PacketDispatcher.new()


func _init(world_connection: Transport) -> void:
	world = world_connection
	_dispatcher.state = Opcodes.STATE_IN_WORLD
	_dispatcher.register(Opcodes.SMSG_DUNGEON_OFFER, func(f: Dictionary) -> void:
		if f["dungeon_id"] == 0:
			offer = {}
			offer_ended.emit()
		else:
			offer = f
			offered.emit(f))
	_dispatcher.register(Opcodes.SMSG_DUNGEON_STATE, func(f: Dictionary) -> void:
		state = f if f["dungeon_id"] != 0 else {}
		if not state.is_empty():
			offer = {}
		Log.info("dungeon.state", {"dungeon_id": f["dungeon_id"], "killed": killed()})
		state_changed.emit(state))
	_dispatcher.register(Opcodes.SMSG_DUNGEON_RESULT, func(f: Dictionary) -> void:
		result.emit(Opcodes.DungeonResult.find_key(f["result"]), f["result"] == Opcodes.DungeonResult.DUNGEON_OK))
	_dispatcher.listen(world)


## Leaving the world: stops listening to the server.
func close() -> void:
	_dispatcher.close()


func is_inside() -> bool:
	return not state.is_empty()


## Bosses already dead in our copy.
func killed() -> int:
	return state.get("bosses", []).filter(func(b: Dictionary) -> bool: return b["killed"] == 1).size()


func enter() -> void:
	if not offer.is_empty():
		world.send_fields(Opcodes.CMSG_DUNGEON_ENTER, {"dungeon_id": offer["dungeon_id"]})


func leave() -> void:
	world.send_fields(Opcodes.CMSG_DUNGEON_LEAVE, {})


func reset() -> void:
	if not offer.is_empty():
		world.send_fields(Opcodes.CMSG_DUNGEON_RESET, {"dungeon_id": offer["dungeon_id"]})
