class_name QuestController
extends RefCounted
## Quests (16): the "!" and "?" over quest givers, the giver's list, the
## details to accept, progress, turning in with a reward to choose, the log
## (20 slots) and reputation. Texts arrive already in Spanish in the packets.
##
## The server sends the whole log only on entering the world (16): after that,
## the log is kept here with what each message says.

signal giver_status_changed(npc_guid: int, status: int)
signal list_opened(fields: Dictionary)
signal details_opened(fields: Dictionary)
signal reward_offered(fields: Dictionary)
signal log_changed
signal message(text: String, color_token: String)
signal reputation_changed
## For the sounds and the hints: a quest taken, finished and handed in.
signal quest_accepted(quest_id: int)
signal quest_completed(quest_id: int)
signal quest_rewarded(quest_id: int)
signal areas_changed

## SMSG_QUEST_AREAS: this "objective" is where the quest is handed in.
const TURN_IN := 255
const MAX_OBJECTIVES := 4

var world: Transport
var giver_status := {}  # npc_guid -> QuestGiverStatus
var log_entries: Array = []
var max_entries := 20
var reputation := {}  # faction_id -> standing
var watched_faction := 0  # the one the HUD shows; 0, none
static var _reputation_data := {}
var texts: QuestTexts
var _required := {}  # quest_id -> {objective index -> how many}
var _areas := {}  # quest_id -> [{objective, map_id, x, y, radius}]
var _dispatcher := PacketDispatcher.new()


func _init(world_connection: Transport, quest_texts: QuestTexts = QuestTexts.new()) -> void:
	world = world_connection
	texts = quest_texts
	_dispatcher.state = Opcodes.STATE_IN_WORLD
	_dispatcher.register(Opcodes.SMSG_QUESTGIVER_STATUS, func(f: Dictionary) -> void:
		giver_status[f["npc_guid"]] = f["status"]
		giver_status_changed.emit(f["npc_guid"], f["status"]))
	_dispatcher.register(Opcodes.SMSG_QUESTGIVER_QUEST_LIST, func(f: Dictionary) -> void:
		for q in f["quests"]:
			texts.learn(q["quest_id"], q["title"])
		list_opened.emit(f))
	_dispatcher.register(Opcodes.SMSG_QUEST_DETAILS, func(f: Dictionary) -> void:
		texts.learn(f["quest_id"], f["title"], f["objectives"])
		details_opened.emit(f))
	_dispatcher.register(Opcodes.SMSG_QUESTGIVER_OFFER_REWARD, func(f: Dictionary) -> void: reward_offered.emit(f))
	_dispatcher.register(Opcodes.SMSG_QUEST_RESULT, func(f: Dictionary) -> void:
		var key: String = Opcodes.QuestResult.find_key(f["result"])
		var ok: bool = f["result"] == Opcodes.QuestResult.QUEST_RESULT_ACCEPTED or f["result"] == Opcodes.QuestResult.QUEST_RESULT_ABANDONED
		message.emit(TranslationServer.translate(key).format({"title": texts.title(f["quest_id"])}), "gold" if ok else "error")
		if f["result"] == Opcodes.QuestResult.QUEST_RESULT_ACCEPTED:
			_add_to_log(f["quest_id"], f["slot"])
			quest_accepted.emit(f["quest_id"])
		elif f["result"] == Opcodes.QuestResult.QUEST_RESULT_ABANDONED:
			_remove_from_log(f["quest_id"]))
	_dispatcher.register(Opcodes.SMSG_QUESTUPDATE_PROGRESS, _on_progress)
	_dispatcher.register(Opcodes.SMSG_QUESTUPDATE_COMPLETE, func(f: Dictionary) -> void:
		_set_state(f["quest_id"], Opcodes.QuestState.QUEST_COMPLETE)
		quest_completed.emit(f["quest_id"])
		message.emit(TranslationServer.translate("QUEST_COMPLETE_MESSAGE").format({"title": texts.title(f["quest_id"])}), "gold"))
	_dispatcher.register(Opcodes.SMSG_QUESTUPDATE_FAILED, func(f: Dictionary) -> void:
		if f["reason"] == Opcodes.QuestFailReason.QUEST_FAIL_CYCLE_ENDED:
			_remove_from_log(f["quest_id"])  # an expired errand leaves the log (R31)
		else:
			_set_state(f["quest_id"], Opcodes.QuestState.QUEST_FAILED)
		message.emit(TranslationServer.translate("QUEST_FAILED_MESSAGE").format({"title": texts.title(f["quest_id"])}), "error"))
	_dispatcher.register(Opcodes.SMSG_QUEST_REWARD, func(f: Dictionary) -> void:
		_remove_from_log(f["quest_id"])
		quest_rewarded.emit(f["quest_id"])
		message.emit(TranslationServer.translate("QUEST_REWARDED").format({"title": texts.title(f["quest_id"]),
			"xp": f["xp"], "money": LootController.format_money(f["money"])}), "gold"))
	_dispatcher.register(Opcodes.SMSG_QUEST_LOG, func(f: Dictionary) -> void:
		max_entries = f["max_entries"]
		log_entries = f["entries"]
		for e in log_entries:
			texts.learn(e["quest_id"], e["title"])
		log_changed.emit())
	_dispatcher.register(Opcodes.SMSG_QUEST_AREAS, func(f: Dictionary) -> void:
		_areas[f["quest_id"]] = f["areas"]
		areas_changed.emit())
	_dispatcher.register(Opcodes.SMSG_REPUTATION_LIST, func(f: Dictionary) -> void:
		for r in f["factions"]:
			reputation[r["faction_id"]] = r["standing"]
		watched_faction = f["watched_faction_id"]
		reputation_changed.emit())
	_dispatcher.register(Opcodes.SMSG_REPUTATION_UPDATE, func(f: Dictionary) -> void:
		reputation[f["faction_id"]] = f["standing"]
		reputation_changed.emit())
	_dispatcher.listen(world)


## Leaving the world: stops listening to the server.
func close() -> void:
	_dispatcher.close()


## The server keeps it and does not answer: only the factions we know can be watched.
func watch(faction_id: int) -> void:
	if faction_id != 0 and not reputation.has(faction_id):
		return
	watched_faction = faction_id
	world.send_fields(Opcodes.CMSG_SET_WATCHED_FACTION, {"faction_id": faction_id})
	reputation_changed.emit()


## Factions and tiers (client/data/reputation.json, generated).
static func reputation_data() -> Dictionary:
	if _reputation_data.is_empty():
		_reputation_data = JSON.parse_string(FileAccess.get_file_as_string("res://data/reputation.json"))
	return _reputation_data


static func faction(faction_id: int) -> Dictionary:
	for f in reputation_data()["factions"]:
		if int(f["id"]) == faction_id:
			return f
	return {}


func query_status(npc_guid: int) -> void:
	world.send_fields(Opcodes.CMSG_QUESTGIVER_STATUS_QUERY, {"npc_guid": npc_guid})


## The sign of a giver depends on what we have done and on our level: asks
## again for everyone in sight. The server only says it when asked (R7).
func refresh_givers() -> void:
	for guid in giver_status:
		query_status(guid)


## A giver that went out of sight.
func forget_giver(npc_guid: int) -> void:
	giver_status.erase(npc_guid)


## The quest of the log, or {}.
func entry(quest_id: int) -> Dictionary:
	for e in log_entries:
		if e["quest_id"] == quest_id:
			return e
	return {}


func is_complete(quest_id: int) -> bool:
	return entry(quest_id).get("state", -1) == Opcodes.QuestState.QUEST_COMPLETE


## The objectives of a quest of the log: [{text, current, required, done}].
## required is 0 if we do not know it (its details were never seen here).
func objectives_of(quest_id: int) -> Array[Dictionary]:
	var e := entry(quest_id)
	var known := texts.objectives(quest_id)
	var required: Dictionary = _required.get(quest_id, {})
	var list: Array[Dictionary] = []
	for i in MAX_OBJECTIVES:
		var current := int(e.get("progress%d" % i, 0))
		var need := int(required.get(i, known[i]["count"] if i < known.size() else 0))
		if i >= known.size() and need == 0 and current == 0:
			continue
		list.append({"index": i, "text": known[i]["text"] if i < known.size() else "", "current": current, "required": need,
			"done": need > 0 and current >= need or e.get("state", -1) == Opcodes.QuestState.QUEST_COMPLETE})
	return list


## Where to go now on a map, for the marks: the objectives that are missing or,
## once they are done, who to hand the quest in to.
## [{quest_id, objective, at (tiles), radius (0: a point), turn_in}]
func places_to_go(map_id: int) -> Array[Dictionary]:
	var list: Array[Dictionary] = []
	for e in log_entries:
		if e["state"] == Opcodes.QuestState.QUEST_FAILED:
			continue
		var complete: bool = e["state"] == Opcodes.QuestState.QUEST_COMPLETE
		var done := objectives_of(e["quest_id"]).filter(func(o: Dictionary) -> bool: return o["done"]).map(func(o: Dictionary) -> int: return o["index"])
		for a in _areas.get(e["quest_id"], []):
			var turn_in: bool = a["objective"] == TURN_IN
			if a["map_id"] == map_id and turn_in == complete and (turn_in or not done.has(a["objective"])):
				list.append({"quest_id": e["quest_id"], "objective": a["objective"], "at": Vector2(a["x"], a["y"]), "radius": a["radius"], "turn_in": turn_in})
	return list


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


func _on_progress(f: Dictionary) -> void:
	var known := texts.objectives(f["quest_id"])
	var text: String = known[f["index"]]["text"] if f["index"] < known.size() else texts.title(f["quest_id"])
	var required: Dictionary = _required.get_or_add(f["quest_id"], {})
	required[f["index"]] = f["required"]
	var e := entry(f["quest_id"])
	if not e.is_empty() and f["index"] < MAX_OBJECTIVES:
		e["progress%d" % f["index"]] = f["current"]
		# Items can be lost: it was finished and it is not any more (R10).
		if f["current"] < f["required"] and e["state"] == Opcodes.QuestState.QUEST_COMPLETE:
			e["state"] = Opcodes.QuestState.QUEST_INCOMPLETE
			refresh_givers()
		log_changed.emit()
	message.emit("%s: %d/%d" % [text, f["current"], f["required"]], "gold")


func _add_to_log(quest_id: int, slot: int) -> void:
	if entry(quest_id).is_empty():
		var e := {"slot": slot, "quest_id": quest_id, "title": texts.title(quest_id), "state": Opcodes.QuestState.QUEST_INCOMPLETE, "seconds_left": 0}
		for i in MAX_OBJECTIVES:
			e["progress%d" % i] = 0
		log_entries.append(e)
	log_changed.emit()
	refresh_givers()


func _remove_from_log(quest_id: int) -> void:
	log_entries = log_entries.filter(func(e: Dictionary) -> bool: return e["quest_id"] != quest_id)
	_required.erase(quest_id)
	_areas.erase(quest_id)
	log_changed.emit()
	areas_changed.emit()
	refresh_givers()


func _set_state(quest_id: int, state: int) -> void:
	var e := entry(quest_id)
	if not e.is_empty():
		e["state"] = state
		log_changed.emit()
	refresh_givers()
