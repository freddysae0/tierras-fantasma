class_name EconomyController
extends RefCounted
## Money and vendors (11): the money we carry, a vendor's list, buying,
## selling, buyback and repairs. Vendors work by item template and count.

signal money_changed(money: int, delta: int)
signal vendor_opened(fields: Dictionary)
signal buyback_changed(items: Array)
signal result(text_key: String, ok: bool)

var world: Transport
var money := 0
var vendor := {}  # the open vendor list
var buyback: Array = []
var _next_request := 1
var _dispatcher := PacketDispatcher.new()


func _init(world_connection: Transport) -> void:
	world = world_connection
	_dispatcher.state = Opcodes.STATE_IN_WORLD
	_dispatcher.register(Opcodes.SMSG_MONEY_UPDATE, func(f: Dictionary) -> void:
		money = f["money"]
		money_changed.emit(money, -f["delta"] if f["delta_negative"] == 1 else f["delta"]))
	_dispatcher.register(Opcodes.SMSG_LIST_INVENTORY, func(f: Dictionary) -> void:
		vendor = f
		vendor_opened.emit(f))
	_dispatcher.register(Opcodes.SMSG_BUYBACK_LIST, func(f: Dictionary) -> void:
		buyback = f["items"]
		buyback_changed.emit(buyback))
	_dispatcher.register(Opcodes.SMSG_VENDOR_RESULT, func(f: Dictionary) -> void:
		result.emit(Opcodes.VendorResult.find_key(f["result"]), f["result"] == Opcodes.VendorResult.VENDOR_OK))
	_dispatcher.listen(world)


## Leaving the world: stops listening to the server.
func close() -> void:
	_dispatcher.close()


func open_vendor(vendor_guid: int) -> void:
	world.send_fields(Opcodes.CMSG_LIST_INVENTORY, {"vendor_guid": vendor_guid})


func is_vendor_open() -> bool:
	return not vendor.is_empty()


func close_vendor() -> void:
	vendor = {}


## Buys one batch; expected_total is the price the window shows (the server
## refuses with VENDOR_PRICE_CHANGED if it changed).
func buy(item: Dictionary) -> void:
	world.send_fields(Opcodes.CMSG_BUY_ITEM, {"request_id": _request_id(), "vendor_guid": vendor["vendor_guid"],
		"item_entry": item["item_entry"], "count": maxi(1, item["batch"]), "expected_total": item["price"]})


func sell(item_entry: int, count: int) -> void:
	if is_vendor_open():
		world.send_fields(Opcodes.CMSG_SELL_ITEM, {"request_id": _request_id(), "vendor_guid": vendor["vendor_guid"],
			"item_entry": item_entry, "count": count})


func buy_back(slot: int) -> void:
	world.send_fields(Opcodes.CMSG_BUYBACK_ITEM, {"request_id": _request_id(), "vendor_guid": vendor["vendor_guid"], "buyback_slot": slot})


## item_guid 0 = repair everything.
func repair_all() -> void:
	world.send_fields(Opcodes.CMSG_REPAIR_ITEM, {"request_id": _request_id(), "vendor_guid": vendor["vendor_guid"], "item_guid": 0})


func _request_id() -> int:
	_next_request += 1
	return _next_request
