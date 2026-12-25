class_name TradeController
extends RefCounted
## Trading with another player (11, R15-R24): a proposal, the two offers and
## the two acceptances. Any change drops both, and the server checks it all.

signal proposed(other_guid: int)
signal opened
signal changed
signal closed
signal message(text_key: String, ok: bool)

const SLOTS := 6

var world: Transport
var trade_id := 0
var other_guid := 0
var is_open := false
## We proposed it: the window opens without asking us.
var _ours := false
var offer := {}  # SMSG_TRADE_UPDATE
var _unlock_at := 0  # msec when we can accept
var _dispatcher := PacketDispatcher.new()


func _init(world_connection: Transport) -> void:
	world = world_connection
	_dispatcher.state = Opcodes.STATE_IN_WORLD
	_dispatcher.register(Opcodes.SMSG_TRADE_STATUS, _on_status)
	_dispatcher.register(Opcodes.SMSG_TRADE_UPDATE, func(f: Dictionary) -> void:
		trade_id = f["trade_id"]
		offer = f
		_unlock_at = Time.get_ticks_msec() + f["accept_unlock_in_ms"]
		changed.emit())
	_dispatcher.listen(world)


## Leaving the world: stops listening to the server.
func close() -> void:
	_dispatcher.close()


func propose(target_guid: int) -> void:
	_ours = true
	world.send_fields(Opcodes.CMSG_INITIATE_TRADE, {"target_guid": target_guid})


func answer(accept: bool) -> void:
	world.send_fields(Opcodes.CMSG_BEGIN_TRADE if accept else Opcodes.CMSG_CANCEL_TRADE, {"trade_id": trade_id})


func put(slot: int, item_entry: int, count: int) -> void:
	world.send_fields(Opcodes.CMSG_SET_TRADE_ITEM, {"trade_id": trade_id, "trade_slot": slot, "item_entry": item_entry, "count": count})


## In the first free slot; false if there is none.
func put_anywhere(item_entry: int, count: int) -> bool:
	for slot in SLOTS:
		if item_in("my_items", slot).is_empty():
			put(slot, item_entry, count)
			return true
	return false


func take_back(slot: int) -> void:
	world.send_fields(Opcodes.CMSG_CLEAR_TRADE_ITEM, {"trade_id": trade_id, "trade_slot": slot})


func set_money(amount: int) -> void:
	world.send_fields(Opcodes.CMSG_SET_TRADE_MONEY, {"trade_id": trade_id, "amount": amount})


func accept() -> void:
	if can_accept():
		world.send_fields(Opcodes.CMSG_ACCEPT_TRADE, {"trade_id": trade_id, "revision": offer["revision"]})


func unaccept() -> void:
	world.send_fields(Opcodes.CMSG_UNACCEPT_TRADE, {"trade_id": trade_id})


func cancel() -> void:
	if is_open:
		world.send_fields(Opcodes.CMSG_CANCEL_TRADE, {"trade_id": trade_id})


## After each change there are 2 seconds to look at it (R20).
func can_accept() -> bool:
	return is_open and not offer.is_empty() and offer["my_accepted"] == 0 and Time.get_ticks_msec() >= _unlock_at


## [param side]: "my_items" or "their_items".
func item_in(side: String, slot: int) -> Dictionary:
	for item in offer.get(side, []):
		if item["trade_slot"] == slot:
			return item
	return {}


func _on_status(f: Dictionary) -> void:
	var reason: int = f["reason"]
	match f["status"]:
		Opcodes.TradeStatus.TRADE_PROPOSED:
			trade_id = f["trade_id"]
			other_guid = f["other_guid"]
			if _ours:
				message.emit("TRADE_PROPOSED", true)
			else:
				proposed.emit(other_guid)
		Opcodes.TradeStatus.TRADE_OPEN:
			trade_id = f["trade_id"]
			other_guid = f["other_guid"]
			if not is_open:
				is_open = true
				_ours = false
				offer = {}
				opened.emit()
			if reason != Opcodes.TradeReason.TRADE_REASON_NONE:  # this change was not accepted
				message.emit(Opcodes.TradeReason.find_key(reason), false)
				changed.emit()
		Opcodes.TradeStatus.TRADE_ACCEPTED_BY_OTHER:
			changed.emit()
		_:
			var ok: bool = f["status"] == Opcodes.TradeStatus.TRADE_COMPLETE
			is_open = false
			_ours = false
			offer = {}
			trade_id = 0
			message.emit("TRADE_COMPLETE" if ok else Opcodes.TradeReason.find_key(reason), ok)
			closed.emit()
