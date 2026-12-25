class_name VendorWindow
extends GameWindow
## Vendor (11): what it sells (click to buy one batch), the buyback list and
## "Repair all". To sell, right click an item in the bags while it is open.

var economy: EconomyController
var inventory: InventoryState
var _list := UiKit.vbox(2)
var _buyback := UiKit.vbox(2)
var _status := UiKit.label("", "Status")
var _repair: Button
## Of each list, item entry -> its lines, [button, text with {name}]: the names
## arrive later, one by one, and each only touches its own lines.
var _lines := {_list: {}, _buyback: {}}


func _init() -> void:
	super("VENDOR_TITLE", Vector2(280, 220))
	name = "VendorWindow"


func setup(controller: EconomyController, inv: InventoryState) -> void:
	economy = controller
	inventory = inv
	controller.vendor_opened.connect(func(_f: Dictionary) -> void:
		open()
		_rebuild())
	controller.buyback_changed.connect(func(_i: Array) -> void: _rebuild_buyback())
	controller.result.connect(func(key: String, ok: bool) -> void: UiKit.show_status(_status, "" if ok else key, not ok))
	inv.template_arrived.connect(_show_name)


func _ready() -> void:
	super()
	body.add_child(UiKit.label("VENDOR_HINT"))
	body.add_child(_list)
	body.add_child(UiKit.label("VENDOR_BUYBACK"))
	body.add_child(_buyback)
	_repair = UiKit.button("VENDOR_REPAIR", func() -> void: economy.repair_all(), "Repair")
	body.add_child(_repair)
	body.add_child(_status)


func close() -> void:
	super()
	economy.close_vendor()


func _rebuild() -> void:
	_clear(_list)
	if economy.vendor.is_empty():
		return
	_repair.visible = economy.vendor["can_repair"] == 1
	for item in economy.vendor["items"]:
		var text := "{name}%s · %s" % [(" ×%d" % item["batch"]) if item["batch"] > 1 else "", LootController.format_money(item["price"])]
		if item["stock"] >= 0:
			text += " (%d)" % item["stock"]
		var b := _add_line(_list, item["item_entry"], text, economy.buy.bind(item))
		b.disabled = item["stock"] == 0
	_rebuild_buyback()


## Apart: it arrives right after the goods, and they are many to do twice.
func _rebuild_buyback() -> void:
	_clear(_buyback)
	if economy.vendor.is_empty():
		return
	for item in economy.buyback:
		_add_line(_buyback, item["item_entry"], "{name} ×%d · %s" % [item["count"], LootController.format_money(item["price"])],
			economy.buy_back.bind(item["buyback_slot"]))


func _clear(list: Control) -> void:
	for child in list.get_children():
		child.queue_free()
	_lines[list].clear()


func _add_line(list: Control, entry: int, text: String, on_pressed: Callable) -> Button:
	var b := UiKit.dynamic_button("", on_pressed)
	b.alignment = HORIZONTAL_ALIGNMENT_LEFT
	list.add_child(b)
	_lines[list].get_or_add(entry, []).append([b, text])
	_show_name(entry)
	return b


func _show_name(entry: int) -> void:
	var lines: Array = _lines[_list].get(entry, []) + _lines[_buyback].get(entry, [])
	if lines.is_empty():
		return
	var t := inventory.template(entry)
	for line in lines:
		line[0].text = line[1].format({"name": t.get("name", "…")})
		UiKit.color_text(line[0], BagsWindow.quality_color(int(t.get("quality", 1))))
