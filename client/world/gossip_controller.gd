class_name GossipController
extends RefCounted
## Talking to an NPC (08): CMSG_GOSSIP_HELLO opens its menu; choosing an option
## sends CMSG_GOSSIP_SELECT_OPTION; the server closes it (or opens a vendor,
## trainer… which those systems handle).

signal menu_opened(menu: Dictionary)
signal menu_closed
signal failed(text_key: String)
## An option was chosen: the client opens the matching window (vendor,
## trainer, post house…) as well as telling the server.
signal option_chosen(npc_guid: int, action: int)

var world: Transport
var menu := {}
var _dispatcher := PacketDispatcher.new()


func _init(world_connection: Transport) -> void:
	world = world_connection
	_dispatcher.state = Opcodes.STATE_IN_WORLD
	_dispatcher.register(Opcodes.SMSG_GOSSIP_MENU, func(f: Dictionary) -> void:
		menu = f
		menu_opened.emit(f))
	_dispatcher.register(Opcodes.SMSG_GOSSIP_CLOSE, func(_f: Dictionary) -> void:
		menu = {}
		menu_closed.emit())
	_dispatcher.register(Opcodes.SMSG_GOSSIP_FAILED, func(f: Dictionary) -> void:
		failed.emit(Opcodes.GossipFailure.find_key(f["reason"])))
	_dispatcher.listen(world)


## Leaving the world: stops listening to the server.
func close() -> void:
	_dispatcher.close()


func hello(npc_guid: int) -> void:
	world.send_fields(Opcodes.CMSG_GOSSIP_HELLO, {"npc_guid": npc_guid})


func select(option_index: int) -> void:
	if menu.is_empty():
		return
	var npc: int = menu["npc_guid"]
	world.send_fields(Opcodes.CMSG_GOSSIP_SELECT_OPTION, {"npc_guid": npc, "option_index": option_index})
	for option in menu["options"]:
		if option["index"] == option_index:
			option_chosen.emit(npc, option["action"])
