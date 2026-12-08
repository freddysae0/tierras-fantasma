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


func _init() -> void:
	super("VENDOR_TITLE", Vector2(280, 220))
	name = "VendorWindow"


func setup(controller: EconomyController, inv: InventoryState) -> void:
	economy = controller
	inventory = inv
	controller.vendor_opened.connect(func(_f: Dictionary) -> void:
		open()
		_rebuild())
	controller.buyback_changed.connect(func(_i: Array) -> void: _rebuild())
	controller.result.connect(func(key: String, ok: bool) -> void: UiKit.show_status(_status, "" if ok else key, not ok))
	inv.template_arrived.connect(func(_e: int) -> void:
		if visible:
			_rebuild())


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
	for child in _list.get_children() + _buyback.get_children():
		child.queue_free()
	if economy.vendor.is_empty():
		return
	_repair.visible = economy.vendor["can_repair"] == 1
	for item in economy.vendor["items"]:
		var t := inventory.template(item["item_entry"])
		var text := "%s%s · %s" % [t.get("name", "…"), (" ×%d" % item["batch"]) if item["batch"] > 1 else "", LootController.format_money(item["price"])]
		if item["stock"] >= 0:
			text += " (%d)" % item["stock"]
		var b := UiKit.dynamic_button(text, economy.buy.bind(item))
		b.alignment = HORIZONTAL_ALIGNMENT_LEFT
		b.modulate = BagsWindow.quality_color(int(t.get("quality", 1)))
		b.disabled = item["stock"] == 0
		_list.add_child(b)
	for item in economy.buyback:
		var t := inventory.template(item["item_entry"])
		var b := UiKit.dynamic_button("%s ×%d · %s" % [t.get("name", "…"), item["count"], LootController.format_money(item["price"])], economy.buy_back.bind(item["buyback_slot"]))
		b.alignment = HORIZONTAL_ALIGNMENT_LEFT
		_buyback.add_child(b)
