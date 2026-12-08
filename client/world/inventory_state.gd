class_name InventoryState
extends RefCounted
## What the character carries (10-inventario-y-equipo.md) and the item
## templates it has seen (09-objetos.md). Filled only from the server: a move
## is a request, and the window shows the result when SMSG_INVENTORY_DELTA
## arrives (or goes back to the server's state on SMSG_INVENTORY_CHANGE_FAILURE).

signal changed
signal template_arrived(entry: int)
signal failed(text_key: String)
signal item_received(entry: int, count: int)

## Address ranges when container = 0 (10, R1).
const EQUIPMENT_SLOTS := 17
const BAG_SLOT_START := 17
const BACKPACK_START := 21
const BACKPACK_SIZE := 16
## inventory_type -> equipment slots that accept it (10, slot table).
const SLOTS_FOR_TYPE := {1: [0], 2: [1], 3: [2], 4: [3], 5: [4], 6: [5], 7: [6], 8: [7], 9: [8], 10: [9],
	11: [10, 11], 12: [12, 13], 13: [14, 15], 14: [14], 15: [14], 16: [15], 17: [15], 18: [16], 19: [16], 20: [17, 18, 19, 20]}

var world: Transport
var slots := {}  # Vector2i(container, slot) -> instance fields
var templates := {}  # entry -> SMSG_ITEM_QUERY_RESPONSE fields
var _asked := {}
var _next_request := 1
var _dispatcher := PacketDispatcher.new()


func _init(world_connection: Transport) -> void:
	world = world_connection
	_dispatcher.state = Opcodes.STATE_IN_WORLD
	_dispatcher.register(Opcodes.SMSG_INVENTORY_SNAPSHOT, _on_snapshot)
	_dispatcher.register(Opcodes.SMSG_INVENTORY_DELTA, _on_delta)
	_dispatcher.register(Opcodes.SMSG_INVENTORY_CHANGE_FAILURE, func(f: Dictionary) -> void:
		failed.emit("INV_%s" % Opcodes.InventoryError.find_key(f["error"]).trim_prefix("INV_"))
		changed.emit())
	_dispatcher.register(Opcodes.SMSG_ITEM_QUERY_RESPONSE, _on_template)
	_dispatcher.register(Opcodes.SMSG_ITEM_PUSH_RESULT, func(f: Dictionary) -> void:
		template(f["entry"])
		item_received.emit(f["entry"], f["count"]))
	world.packet_received.connect(_dispatcher.dispatch)


func dispatch(opcode: int, payload: PackedByteArray) -> void:
	_dispatcher.dispatch(opcode, payload)


func item_at(container: int, slot: int) -> Dictionary:
	return slots.get(Vector2i(container, slot), {})


## The template of an item, asking the server the first time (cached).
func template(entry: int) -> Dictionary:
	if not templates.has(entry) and not _asked.has(entry):
		_asked[entry] = true
		world.send_fields(Opcodes.CMSG_ITEM_QUERY, {"entry": entry})
	return templates.get(entry, {})


func move(src: Vector2i, dst: Vector2i) -> void:
	var item := item_at(src.x, src.y)
	if item.is_empty() or src == dst:
		return
	world.send_fields(Opcodes.CMSG_SWAP_ITEM, {"request_id": _request_id(), "src_container": src.x, "src_slot": src.y,
		"src_item_guid": item["item_guid"], "dst_container": dst.x, "dst_slot": dst.y,
		"dst_item_guid": item_at(dst.x, dst.y).get("item_guid", 0)})


func split(src: Vector2i, dst: Vector2i, count: int) -> void:
	var item := item_at(src.x, src.y)
	if item.is_empty():
		return
	world.send_fields(Opcodes.CMSG_SPLIT_ITEM, {"request_id": _request_id(), "src_container": src.x, "src_slot": src.y,
		"src_item_guid": item["item_guid"], "dst_container": dst.x, "dst_slot": dst.y, "count": count})


## Right click: equip what can be equipped; take off what is equipped.
func use_slot(at: Vector2i) -> void:
	var item := item_at(at.x, at.y)
	if item.is_empty():
		return
	var fields := {"request_id": _request_id(), "src_container": at.x, "src_slot": at.y, "src_item_guid": item["item_guid"]}
	if at.x == 0 and at.y < EQUIPMENT_SLOTS:
		world.send_fields(Opcodes.CMSG_AUTOSTORE_ITEM, fields)
	elif int(template(item["entry"]).get("inventory_type", 0)) > 0:
		fields["confirm_bind"] = 1
		world.send_fields(Opcodes.CMSG_AUTOEQUIP_ITEM, fields)


func destroy(at: Vector2i, confirm: bool) -> void:
	var item := item_at(at.x, at.y)
	if item.is_empty():
		return
	world.send_fields(Opcodes.CMSG_DESTROY_ITEM, {"request_id": _request_id(), "container": at.x, "slot": at.y,
		"item_guid": item["item_guid"], "count": item["count"], "confirm": int(confirm)})


## Whether destroying it needs a confirmation (uncommon or better, R15).
func needs_destroy_confirm(at: Vector2i) -> bool:
	var item := item_at(at.x, at.y)
	return not item.is_empty() and int(template(item["entry"]).get("quality", 0)) >= Opcodes.ItemQuality.QUALITY_UNCOMMON


func _request_id() -> int:
	_next_request += 1
	return _next_request


func _on_snapshot(f: Dictionary) -> void:
	slots.clear()
	for s in f["slots"]:
		slots[Vector2i(s["container"], s["slot"])] = s
		template(s["entry"])
	changed.emit()


func _on_delta(f: Dictionary) -> void:
	for s in f["changes"]:
		var at := Vector2i(s["container"], s["slot"])
		if s["item_guid"] == 0:
			slots.erase(at)
		else:
			slots[at] = s
			template(s["entry"])
	changed.emit()


func _on_template(f: Dictionary) -> void:
	templates[f["entry"]] = f
	template_arrived.emit(f["entry"])
	changed.emit()
