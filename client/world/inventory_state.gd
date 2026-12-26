class_name InventoryState
extends RefCounted
## What the character carries (10-inventario-y-equipo.md) and the item
## templates it has seen (09-objetos.md). Filled only from the server: a move
## is a request, and the window shows the result when SMSG_INVENTORY_UPDATE
## arrives (or goes back to the server's state on SMSG_INVENTORY_ERROR).

signal changed
signal template_arrived(entry: int)
signal failed(text_key: String)

## Address ranges when container = 0 (10, R1): 17 equipment slots, 4 bag
## slots, a backpack of 16.
const EQUIPMENT_SLOTS := 17
const BAG_SLOT_START := 17
const BACKPACK_START := 21
const BACKPACK_SIZE := 16
## inventory_type -> equipment slots that accept it (10, slot table).
const SLOTS_FOR_TYPE := {1: [0], 2: [1], 3: [2], 4: [3], 5: [4], 6: [5], 7: [6], 8: [7], 9: [8], 10: [9],
	11: [10, 11], 12: [12, 13], 13: [14, 15], 14: [14], 15: [14], 16: [15], 17: [15], 18: [16], 19: [16], 20: [17, 18, 19, 20]}
## Quality from which destroying asks for confirmation (uncommon, R15).
const QUALITY_UNCOMMON := 2

var world: Transport
## Vector2i(container, slot) -> {container, slot, item_guid, item_id, count}
var slots := {}
## container -> size
var containers := {}
## item_guid -> SMSG_ITEM_INSTANCE_DATA fields (durability, bound…)
var instances := {}
## entry -> SMSG_ITEM_QUERY_RESPONSE fields (found = 0 kept too: never asked again)
var templates := {}
## What we asked for, for who only gets the number back: request_id -> {what, item_id}
var _asked := {}
var _queries := QueryQueue.new(_ask_server)
var _next_request := 1
var _dispatcher := PacketDispatcher.new()


func _init(world_connection: Transport) -> void:
	world = world_connection
	_dispatcher.state = Opcodes.STATE_IN_WORLD
	_dispatcher.register(Opcodes.SMSG_INVENTORY_FULL, _on_full)
	_dispatcher.register(Opcodes.SMSG_INVENTORY_UPDATE, _on_update)
	_dispatcher.register(Opcodes.SMSG_INVENTORY_ERROR, func(f: Dictionary) -> void:
		failed.emit(Opcodes.InventoryError.find_key(f["error"]))
		changed.emit())  # nothing changed: redraw the server's state
	_dispatcher.register(Opcodes.SMSG_USE_ITEM_RESULT, func(f: Dictionary) -> void:
		if f["result"] == Opcodes.UseItemResult.USE_ITEM_CAST_FAILED:
			failed.emit(Opcodes.SpellFailReason.find_key(f["reason"]))
		elif f["result"] != Opcodes.UseItemResult.USE_ITEM_OK:
			failed.emit(Opcodes.UseItemResult.find_key(f["result"])))
	_dispatcher.register(Opcodes.SMSG_ITEM_QUERY_RESPONSE, _on_template)
	_dispatcher.register(Opcodes.SMSG_ITEM_INSTANCE_DATA, func(f: Dictionary) -> void:
		instances[f["item_guid"]] = f
		changed.emit())
	_dispatcher.register(Opcodes.SMSG_DURABILITY_UPDATE, func(f: Dictionary) -> void:
		for item in f["items"]:
			var data: Dictionary = instances.get(item["item_guid"], {})
			data["durability"] = item["durability"]
			data["max_durability"] = item["max_durability"]
			instances[item["item_guid"]] = data
		changed.emit())
	_dispatcher.listen(world)


## Leaving the world: stops listening to the server.
func close() -> void:
	_dispatcher.close()


func dispatch(opcode: int, payload: PackedByteArray) -> void:
	_dispatcher.dispatch(opcode, payload)


func item_at(container: int, slot: int) -> Dictionary:
	return slots.get(Vector2i(container, slot), {})


## The template of an item, asking the server the first time (cached, also
## when it does not exist: found = 0 is never asked again).
func template(entry: int) -> Dictionary:
	if not templates.has(entry):
		_queries.want(entry)
	var t: Dictionary = templates.get(entry, {})
	return t if int(t.get("found", 0)) == 1 else {}


func _ask_server(entry: int) -> void:
	world.send_fields(Opcodes.CMSG_ITEM_QUERY, {"entry": entry})


## Every frame: asks for the templates that had to wait their turn.
func poll() -> void:
	_queries.poll()


func instance(item_guid: int) -> Dictionary:
	return instances.get(item_guid, {})


## Broken = durability 0 with a maximum above 0 (09): drawn in red.
func is_broken(item_guid: int) -> bool:
	var data := instance(item_guid)
	return int(data.get("max_durability", 0)) > 0 and int(data.get("durability", 1)) == 0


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


## Right click (as in WoW): equip what can be equipped, take off what is equipped
## and use the rest (the server says if it can be used).
func use_slot(at: Vector2i) -> void:
	var item := item_at(at.x, at.y)
	if item.is_empty():
		return
	var fields := {"request_id": _request_id(), "src_container": at.x, "src_slot": at.y, "src_item_guid": item["item_guid"]}
	if at.x == 0 and at.y < EQUIPMENT_SLOTS:
		world.send_fields(Opcodes.CMSG_AUTOSTORE_ITEM, fields)
	elif int(template(item["item_id"]).get("inventory_type", 0)) > 0:
		world.send_fields(Opcodes.CMSG_EQUIP_ITEM, fields)
	elif not template(item["item_id"]).is_empty():
		_asked[fields["request_id"]] = {"what": "use", "item_id": item["item_id"]}
		world.send_fields(Opcodes.CMSG_USE_ITEM, {"request_id": fields["request_id"], "container": at.x, "slot": at.y,
			"item_guid": item["item_guid"], "target_guid": 0, "confirm_bind": 0})


func destroy(at: Vector2i, confirm: bool) -> void:
	var item := item_at(at.x, at.y)
	if item.is_empty():
		return
	var request_id := _request_id()
	_asked[request_id] = {"what": "destroy", "item_id": item["item_id"]}
	world.send_fields(Opcodes.CMSG_DESTROY_ITEM, {"request_id": request_id, "container": at.x, "slot": at.y,
		"item_guid": item["item_guid"], "count": item["count"], "confirm": int(confirm)})


## What a request was about ({what: "use" or "destroy", item_id}), only once;
## {} for the others.
func take_asked(request_id: int) -> Dictionary:
	var asked: Dictionary = _asked.get(request_id, {})
	_asked.erase(request_id)
	return asked


## Whether destroying it needs a confirmation (uncommon or better, R15).
func needs_destroy_confirm(at: Vector2i) -> bool:
	var item := item_at(at.x, at.y)
	return not item.is_empty() and int(template(item["item_id"]).get("quality", 0)) >= QUALITY_UNCOMMON


## request_id grows with every request (10).
func _request_id() -> int:
	_next_request += 1
	return _next_request


func _on_full(f: Dictionary) -> void:
	slots.clear()
	_apply(f)


func _on_update(f: Dictionary) -> void:
	_apply(f)


func _apply(f: Dictionary) -> void:
	for c in f["containers"]:
		containers[c["container"]] = c["size"]
	for s in f["slots"]:
		var at := Vector2i(s["container"], s["slot"])
		if s["item_guid"] == 0:
			slots.erase(at)
		else:
			slots[at] = s
			template(s["item_id"])
	changed.emit()


func _on_template(f: Dictionary) -> void:
	_queries.answered(f["entry"])
	templates[f["entry"]] = f
	template_arrived.emit(f["entry"])
	changed.emit()
