class_name SupportController
extends RefCounted
## Help and moderation (19) and home and travel (17) from the player's side:
## the GM ticket, reporting a player, GM messages and sanctions, a GM summon,
## the hearthstone, binding at an inn and the post-house routes.

signal ticket_changed(status: Dictionary)
signal ticket_answered(text: String)
signal notice(text: String, color_token: String)
signal summoned(gm_name: String, expires_in_s: int)
signal taxi_nodes(fields: Dictionary)
signal ship_routes(fields: Dictionary)

var world: Transport
var ticket := {}
var _dispatcher := PacketDispatcher.new()


func _init(world_connection: Transport) -> void:
	world = world_connection
	_dispatcher.state = Opcodes.STATE_IN_WORLD
	_dispatcher.register(Opcodes.SMSG_GMTICKET_RESULT, func(f: Dictionary) -> void:
		var ok: bool = f["result"] == Opcodes.GmTicketResult.GMTICKET_OK
		notice.emit(TranslationServer.translate(Opcodes.GmTicketResult.find_key(f["result"])), "gold" if ok else "error")
		get_ticket())
	_dispatcher.register(Opcodes.SMSG_GMTICKET_STATUS, func(f: Dictionary) -> void:
		ticket = f if f["has_ticket"] == 1 else {}
		ticket_changed.emit(ticket))
	_dispatcher.register(Opcodes.SMSG_GMTICKET_RESPONSE, func(f: Dictionary) -> void: ticket_answered.emit(f["response"]))
	_dispatcher.register(Opcodes.SMSG_REPORT_RESULT, func(f: Dictionary) -> void:
		notice.emit(TranslationServer.translate(Opcodes.ReportResult.find_key(f["result"])), "gold"))
	_dispatcher.register(Opcodes.SMSG_GM_MESSAGE, func(f: Dictionary) -> void:
		notice.emit(f["text"], "error" if f["kind"] == Opcodes.GmMessageKind.GM_MESSAGE_WARNING else "gold"))
	_dispatcher.register(Opcodes.SMSG_GM_COMMAND_RESULT, func(f: Dictionary) -> void:
		notice.emit("%s: %s" % [f["command"], f["text"]], "text"))
	_dispatcher.register(Opcodes.SMSG_SANCTION_NOTICE, func(f: Dictionary) -> void:
		notice.emit(TranslationServer.translate(Opcodes.SanctionKindWire.find_key(f["kind"])) + (": " + f["player_reason"] if f["player_reason"] != "" else ""), "error"))
	_dispatcher.register(Opcodes.SMSG_GM_SUMMON_REQUEST, func(f: Dictionary) -> void: summoned.emit(f["gm_name"], f["expires_in_s"]))
	_dispatcher.register(Opcodes.SMSG_HEARTHSTONE_RESULT, func(f: Dictionary) -> void:
		var key: String = Opcodes.HearthstoneResult.find_key(f["result"])
		notice.emit(TranslationServer.translate(key).format({"s": f["seconds"]}), "gold"))
	_dispatcher.register(Opcodes.SMSG_BIND_POINT, func(f: Dictionary) -> void:
		notice.emit(TranslationServer.translate("HEARTH_BOUND").format({"place": f["name"]}), "gold"))
	_dispatcher.register(Opcodes.SMSG_TAXI_NODES, func(f: Dictionary) -> void: taxi_nodes.emit(f))
	_dispatcher.register(Opcodes.SMSG_SHIP_ROUTES, func(f: Dictionary) -> void: ship_routes.emit(f))
	_dispatcher.register(Opcodes.SMSG_TAXI_NODE_DISCOVERED, func(f: Dictionary) -> void:
		notice.emit(TranslationServer.translate("TAXI_DISCOVERED").format({"name": f["name"]}), "gold"))
	_dispatcher.listen(world)


## Leaving the world: stops listening to the server.
func close() -> void:
	_dispatcher.close()


func create_ticket(category: int, text: String) -> void:
	world.send_fields(Opcodes.CMSG_GMTICKET_CREATE, {"category": category, "text": text})


func get_ticket() -> void:
	world.send_fields(Opcodes.CMSG_GMTICKET_GET, {})


func delete_ticket() -> void:
	world.send_fields(Opcodes.CMSG_GMTICKET_DELETE, {})


func report_player(guid: int, category: int, comment: String) -> void:
	world.send_fields(Opcodes.CMSG_REPORT_PLAYER, {"target_guid": guid, "category": category, "comment": comment})


func answer_summon(accept: bool) -> void:
	world.send_fields(Opcodes.CMSG_GM_SUMMON_RESPONSE, {"accept": int(accept)})


func use_hearthstone() -> void:
	world.send_fields(Opcodes.CMSG_USE_HEARTHSTONE, {})


func bind_at(npc_guid: int) -> void:
	world.send_fields(Opcodes.CMSG_BINDER_ACTIVATE, {"npc_guid": npc_guid})


func ask_taxi(npc_guid: int) -> void:
	world.send_fields(Opcodes.CMSG_TAXI_NODES, {"npc_guid": npc_guid})


func take_taxi(npc_guid: int, node_id: int) -> void:
	world.send_fields(Opcodes.CMSG_ACTIVATE_TAXI, {"npc_guid": npc_guid, "dest_node": node_id})


func ask_ships(npc_guid: int) -> void:
	world.send_fields(Opcodes.CMSG_SHIP_ROUTES, {"npc_guid": npc_guid})


func board_ship(npc_guid: int, route_id: int) -> void:
	world.send_fields(Opcodes.CMSG_SHIP_BOARD, {"npc_guid": npc_guid, "route_id": route_id})
