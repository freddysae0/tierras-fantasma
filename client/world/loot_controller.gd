class_name LootController
extends RefCounted
## Looting (12-loot): which corpses we can loot (the sparkle), opening one,
## taking items or the money, and closing. The window shows exactly what the
## server says is left.

signal lootable_changed(guid: int, lootable: bool)
signal opened(loot: Dictionary)
## Something of the open loot is different: taken, or sent again by the server.
signal changed(loot: Dictionary)
signal closed
signal failed(text_key: String)
signal money_received(amount: int)
signal pending(items: int, money: int)

## Open at 2 tiles or less from the corpse; it closes by itself beyond 3 (12).
const OPEN_RANGE := 2.0
const CLOSE_RANGE := 3.0

var world: Transport
var lootable := {}  # guid -> true
var loot := {}  # the open loot: {target_guid, loot_id, money, items: [...], master}
var _master := {}  # SMSG_LOOT_MASTER_LIST, just before the loot it is about
var _left := 0  # the loot we closed: the server may still be refreshing it
var _next_request := 1
var _dispatcher := PacketDispatcher.new()


func _init(world_connection: Transport) -> void:
	world = world_connection
	_dispatcher.state = Opcodes.STATE_IN_WORLD
	_dispatcher.register(Opcodes.SMSG_LOOT_AVAILABLE, func(f: Dictionary) -> void:
		if f["lootable"] == 1:
			lootable[f["target_guid"]] = true
		else:
			lootable.erase(f["target_guid"])
		lootable_changed.emit(f["target_guid"], f["lootable"] == 1))
	_dispatcher.register(Opcodes.SMSG_LOOT_RESPONSE, _on_response)
	_dispatcher.register(Opcodes.SMSG_LOOT_MASTER_LIST, func(f: Dictionary) -> void: _master = f)
	_dispatcher.register(Opcodes.SMSG_LOOT_REMOVED, func(f: Dictionary) -> void:
		if f["loot_id"] == loot.get("loot_id", -1):
			loot["items"] = loot["items"].filter(func(i: Dictionary) -> bool: return i["loot_slot"] != f["loot_slot"])
			changed.emit(loot))
	_dispatcher.register(Opcodes.SMSG_LOOT_MONEY_CLEARED, func(f: Dictionary) -> void:
		if f["loot_id"] == loot.get("loot_id", -1):
			loot["money"] = 0
			changed.emit(loot))
	_dispatcher.register(Opcodes.SMSG_LOOT_RELEASE, func(f: Dictionary) -> void:
		if f["loot_id"] == loot.get("loot_id", -1):
			loot = {}
			closed.emit())
	_dispatcher.register(Opcodes.SMSG_LOOT_ACTION_FAILED, func(f: Dictionary) -> void:
		failed.emit(Opcodes.LootResult.find_key(f["result"])))
	_dispatcher.register(Opcodes.SMSG_LOOT_MONEY_NOTIFY, func(f: Dictionary) -> void: money_received.emit(f["amount"]))
	_dispatcher.register(Opcodes.SMSG_LOOT_PENDING, func(f: Dictionary) -> void: pending.emit(f["items"], f["money"]))
	_dispatcher.listen(world)


## Leaving the world: stops listening to the server.
func close() -> void:
	_dispatcher.close()


func open(target_guid: int) -> void:
	_left = 0
	world.send_fields(Opcodes.CMSG_LOOT, {"target_guid": target_guid})


func take(loot_slot: int) -> void:
	if not loot.is_empty():
		world.send_fields(Opcodes.CMSG_AUTOSTORE_LOOT_ITEM, {"request_id": _request_id(), "loot_id": loot["loot_id"], "loot_slot": loot_slot})


## The master looter gives something to one of the candidates.
func give(loot_slot: int, target_guid: int) -> void:
	if not loot.is_empty():
		world.send_fields(Opcodes.CMSG_LOOT_MASTER_GIVE, {"request_id": _request_id(), "loot_id": loot["loot_id"], "loot_slot": loot_slot, "target_guid": target_guid})


## Whether we share out what has this quality, as the master of the open loot.
func is_ours_to_give(quality: int) -> bool:
	var master: Dictionary = loot.get("master", {})
	return not master.is_empty() and quality >= master["threshold"]


func take_money() -> void:
	if not loot.is_empty() and loot["money"] > 0:
		world.send_fields(Opcodes.CMSG_LOOT_MONEY, {"request_id": _request_id(), "loot_id": loot["loot_id"]})


func take_all() -> void:
	if not loot.is_empty():
		world.send_fields(Opcodes.CMSG_AUTOLOOT_ALL, {"loot_id": loot["loot_id"]})


func release() -> void:
	if not loot.is_empty():
		_left = loot["loot_id"]
		world.send_fields(Opcodes.CMSG_LOOT_RELEASE, {"loot_id": loot["loot_id"]})
		loot = {}
		closed.emit()


func is_open() -> bool:
	return not loot.is_empty()


## Money in copper as gold, silver and copper (as in WoW): each number with its
## coin, a character of assets/font/Coins.ttf.
static func format_money(copper: int) -> String:
	var parts: Array[String] = []
	if copper >= 10000:
		parts.append(TranslationServer.translate("MONEY_GOLD").format({"n": copper / 10000}))
	if copper % 10000 >= 100:
		parts.append(TranslationServer.translate("MONEY_SILVER").format({"n": (copper % 10000) / 100}))
	if copper % 100 > 0 or parts.is_empty():
		parts.append(TranslationServer.translate("MONEY_COPPER").format({"n": copper % 100}))
	return " ".join(parts)


func _request_id() -> int:
	_next_request += 1
	return _next_request


func _on_response(f: Dictionary) -> void:
	if f["result"] != Opcodes.LootResult.LOOT_OK:
		failed.emit(Opcodes.LootResult.find_key(f["result"]))
		return
	var master := _master if _master.get("loot_id", -1) == f["loot_id"] else {}
	_master = {}
	if f["loot_id"] == _left:
		return
	var refreshed: bool = loot.get("loot_id", -1) == f["loot_id"]
	loot = {"target_guid": f["target_guid"], "loot_id": f["loot_id"], "money": f["money"], "master": master,
		"items": f["items"].filter(func(i: Dictionary) -> bool: return i["state"] != Opcodes.LootSlotState.LOOT_SLOT_TAKEN)}
	if refreshed:
		changed.emit(loot)
	else:
		opened.emit(loot)
