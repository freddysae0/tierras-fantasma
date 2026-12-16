class_name QuestController
extends RefCounted
## Quests (16): the "!" and "?" over quest givers, the giver's list, the
## details to accept, progress, turning in with a reward to choose, the log
## (20 slots) and reputation. Texts arrive already in Spanish in the packets.

signal giver_status_changed(npc_guid: int, status: int)
signal list_opened(fields: Dictionary)
signal details_opened(fields: Dictionary)
signal reward_offered(fields: Dictionary)
signal log_changed
signal message(text: String, color_token: String)
signal reputation_changed

var world: Transport
var giver_status := {}  # npc_guid -> QuestGiverStatus
var log_entries: Array = []
var max_entries := 20
var reputation := {}  # faction_id -> standing
var _titles := {}  # quest_id -> title (for progress messages)
var _objectives := {}  # quest_id -> objectives (from details)
var _dispatcher := PacketDispatcher.new()


func _init(world_connection: Transport) -> void:
	world = world_connection
	_dispatcher.state = Opcodes.STATE_IN_WORLD
	_dispatcher.register(Opcodes.SMSG_QUESTGIVER_STATUS, func(f: Dictionary) -> void:
		giver_status[f["npc_guid"]] = f["status"]
		giver_status_changed.emit(f["npc_guid"], f["status"]))
	_dispatcher.register(Opcodes.SMSG_QUESTGIVER_QUEST_LIST, func(f: Dictionary) -> void:
		for q in f["quests"]:
			_titles[q["quest_id"]] = q["title"]
		list_opened.emit(f))
	_dispatcher.register(Opcodes.SMSG_QUEST_DETAILS, func(f: Dictionary) -> void:
		_titles[f["quest_id"]] = f["title"]
		_objectives[f["quest_id"]] = f["objectives"]
		details_opened.emit(f))
	_dispatcher.register(Opcodes.SMSG_QUESTGIVER_OFFER_REWARD, func(f: Dictionary) -> void: reward_offered.emit(f))
	_dispatcher.register(Opcodes.SMSG_QUEST_RESULT, func(f: Dictionary) -> void:
		var key: String = Opcodes.QuestResult.find_key(f["result"])
		var ok: bool = f["result"] == Opcodes.QuestResult.QUEST_RESULT_ACCEPTED or f["result"] == Opcodes.QuestResult.QUEST_RESULT_ABANDONED
		message.emit(TranslationServer.translate(key).format({"title": _titles.get(f["quest_id"], "")}), "gold" if ok else "error"))
	_dispatcher.register(Opcodes.SMSG_QUESTUPDATE_PROGRESS, func(f: Dictionary) -> void:
		var objectives: Array = _objectives.get(f["quest_id"], [])
		var text: String = objectives[f["index"]]["text"] if f["index"] < objectives.size() else _titles.get(f["quest_id"], "")
		message.emit("%s: %d/%d" % [text, f["current"], f["required"]], "gold"))
	_dispatcher.register(Opcodes.SMSG_QUESTUPDATE_COMPLETE, func(f: Dictionary) -> void:
		message.emit(TranslationServer.translate("QUEST_COMPLETE_MESSAGE").format({"title": _titles.get(f["quest_id"], "")}), "gold"))
	_dispatcher.register(Opcodes.SMSG_QUESTUPDATE_FAILED, func(f: Dictionary) -> void:
		message.emit(TranslationServer.translate("QUEST_FAILED_MESSAGE").format({"title": _titles.get(f["quest_id"], "")}), "error"))
	_dispatcher.register(Opcodes.SMSG_QUEST_REWARD, func(f: Dictionary) -> void:
		message.emit(TranslationServer.translate("QUEST_REWARDED").format({"title": _titles.get(f["quest_id"], ""),
			"xp": f["xp"], "money": LootController.format_money(f["money"])}), "gold"))
	_dispatcher.register(Opcodes.SMSG_QUEST_LOG, func(f: Dictionary) -> void:
		max_entries = f["max_entries"]
		log_entries = f["entries"]
		for e in log_entries:
			_titles[e["quest_id"]] = e["title"]
		log_changed.emit())
	_dispatcher.register(Opcodes.SMSG_REPUTATION_LIST, func(f: Dictionary) -> void:
		for r in f["factions"]:
			reputation[r["faction_id"]] = r["standing"]
		reputation_changed.emit())
	_dispatcher.register(Opcodes.SMSG_REPUTATION_UPDATE, func(f: Dictionary) -> void:
		reputation[f["faction_id"]] = f["standing"]
		reputation_changed.emit())
	_dispatcher.listen(world)


## Leaving the world: stops listening to the server.
func close() -> void:
	_dispatcher.close()


func query_status(npc_guid: int) -> void:
	world.send_fields(Opcodes.CMSG_QUESTGIVER_STATUS_QUERY, {"npc_guid": npc_guid})


func is_quest_giver(npc_guid: int) -> bool:
	return giver_status.get(npc_guid, Opcodes.QuestGiverStatus.QUESTGIVER_NONE) != Opcodes.QuestGiverStatus.QUESTGIVER_NONE


func hello(npc_guid: int) -> void:
	world.send_fields(Opcodes.CMSG_QUESTGIVER_HELLO, {"npc_guid": npc_guid})


## From the list: available quests show their details; finished ones offer the reward.
func open_quest(npc_guid: int, quest: Dictionary) -> void:
	if quest["status"] == Opcodes.QuestGiverStatus.QUESTGIVER_REWARD_READY:
		world.send_fields(Opcodes.CMSG_QUESTGIVER_COMPLETE_QUEST, {"npc_guid": npc_guid, "quest_id": quest["quest_id"]})
	else:
		world.send_fields(Opcodes.CMSG_QUESTGIVER_QUERY_QUEST, {"npc_guid": npc_guid, "quest_id": quest["quest_id"]})


func accept(npc_guid: int, quest_id: int) -> void:
	world.send_fields(Opcodes.CMSG_QUESTGIVER_ACCEPT_QUEST, {"npc_guid": npc_guid, "quest_id": quest_id})


func choose_reward(npc_guid: int, quest_id: int, choice_index: int) -> void:
	world.send_fields(Opcodes.CMSG_QUESTGIVER_CHOOSE_REWARD, {"npc_guid": npc_guid, "quest_id": quest_id, "choice_index": choice_index})


func abandon(slot: int) -> void:
	world.send_fields(Opcodes.CMSG_QUESTLOG_REMOVE_QUEST, {"slot": slot})


## "!" (yellow: available, grey: soon), "?" (yellow: reward ready, grey: in progress).
static func marker(status: int) -> Array:
	match status:
		Opcodes.QuestGiverStatus.QUESTGIVER_AVAILABLE: return ["!", "gold"]
		Opcodes.QuestGiverStatus.QUESTGIVER_AVAILABLE_LOW_LEVEL: return ["!", "text_dim"]
		Opcodes.QuestGiverStatus.QUESTGIVER_REWARD_READY: return ["?", "gold"]
		Opcodes.QuestGiverStatus.QUESTGIVER_INCOMPLETE: return ["?", "text_dim"]
	return []
