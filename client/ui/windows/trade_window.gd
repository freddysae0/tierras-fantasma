class_name TradeWindow
extends GameWindow
## Trading with another player (11): what each one gives. Drag an item of the
## bags onto a slot of ours, or right click it; a click on the slot takes it
## back. Any change drops both acceptances.

var trade: TradeController
var inventory: InventoryState
var units: UnitState
var _mine := UiKit.vbox(2)
var _theirs := UiKit.vbox(2)
var _coins: Array[SpinBox] = []
var _their_money := UiKit.dynamic_label("TheirMoney")
var _their_name := UiKit.dynamic_label("TheirName")
var _my_state := UiKit.label("", "MyState")
var _their_state := UiKit.label("", "TheirState")
var _status := UiKit.label("", "Status")
var _accept := UiKit.button("TRADE_ACCEPT", _on_accept, "Accept")


func _init() -> void:
	super("TRADE_TITLE", Vector2(420, 200))
	name = "TradeWindow"


func setup(controller: TradeController, inv: InventoryState, unit_state: UnitState) -> void:
	trade = controller
	inventory = inv
	units = unit_state
	controller.opened.connect(func() -> void:
		UiKit.show_status(_status, "", false)
		for box in _coins:
			box.set_value_no_signal(0)
		open())
	controller.changed.connect(_refresh)
	controller.closed.connect(func() -> void: visible = false)
	controller.message.connect(func(key: String, ok: bool) -> void: UiKit.show_status(_status, key, not ok))
	inv.template_arrived.connect(func(_e: int) -> void: _refresh())


func _ready() -> void:
	super()
	var columns := UiKit.hbox(12)
	body.add_child(columns)
	for side in [[_mine, UiKit.label("TRADE_MINE")], [_theirs, _their_name]]:
		var column := UiKit.vbox(4)
		column.custom_minimum_size.x = 200
		column.size_flags_horizontal = Control.SIZE_EXPAND_FILL
		UiKit.color_text((side[1] as Label), UiTheme.on_paper("gold"))
		column.add_child(side[1])
		column.add_child(side[0])
		columns.add_child(column)
	var money := UiKit.hbox(2)
	for key in ["MONEY_GOLD", "MONEY_SILVER", "MONEY_COPPER"]:
		var box := SpinBox.new()
		box.max_value = 99 if key != "MONEY_GOLD" else 9999
		box.suffix = tr(key).format({"n": ""}).strip_edges()
		box.custom_minimum_size.x = 62
		box.value_changed.connect(func(_v: float) -> void: _send_money())
		_coins.append(box)
		money.add_child(box)
	_mine.get_parent().add_child(money)
	_mine.get_parent().add_child(_my_state)
	_theirs.get_parent().add_child(_their_money)
	_theirs.get_parent().add_child(_their_state)
	_status.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	body.add_child(_status)
	var buttons := UiKit.hbox()
	buttons.add_child(_accept)
	buttons.add_child(UiKit.button("COMMON_CANCEL", close, "Cancel"))
	body.add_child(buttons)


func close() -> void:
	super()
	trade.cancel()


func _on_open() -> void:
	_rebuild()


func _process(_delta: float) -> void:
	if visible:
		_accept.disabled = not trade.can_accept() and int(trade.offer.get("my_accepted", 0)) == 0


func _refresh() -> void:
	if visible:
		_rebuild()


## From the bags (BagsWindow): the whole stack goes in the first free slot.
func add_item(item: Dictionary) -> void:
	if not trade.put_anywhere(item["item_id"], item["count"]):
		UiKit.show_status(_status, "TRADE_FULL", true)


func _on_accept() -> void:
	if int(trade.offer.get("my_accepted", 0)) == 1:
		trade.unaccept()
	else:
		trade.accept()


func _send_money() -> void:
	trade.set_money(int(_coins[0].value) * 10000 + int(_coins[1].value) * 100 + int(_coins[2].value))


func _rebuild() -> void:
	for child in _mine.get_children() + _theirs.get_children():
		child.queue_free()
	_their_name.text = units.unit(trade.other_guid).get("name", "")
	for slot in TradeController.SLOTS:
		var mine := TradeSlot.new()
		mine.slot = slot
		mine.window = self
		mine.pressed.connect(func() -> void:
			if not trade.item_in("my_items", slot).is_empty():
				trade.take_back(slot))
		_fill(mine, trade.item_in("my_items", slot))
		_mine.add_child(mine)
		var theirs := UiKit.dynamic_button("", func() -> void: pass)
		theirs.mouse_default_cursor_shape = Control.CURSOR_ARROW
		_fill(theirs, trade.item_in("their_items", slot))
		_theirs.add_child(theirs)
	_their_money.text = LootController.format_money(int(trade.offer.get("their_money", 0)))
	_my_state.text = "TRADE_ACCEPTED" if int(trade.offer.get("my_accepted", 0)) == 1 else "TRADE_NOT_ACCEPTED"
	_their_state.text = "TRADE_ACCEPTED" if int(trade.offer.get("their_accepted", 0)) == 1 else "TRADE_NOT_ACCEPTED"
	for l: Label in [_my_state, _their_state]:
		UiKit.color_text(l, UiTheme.on_paper("success" if l.text == "TRADE_ACCEPTED" else "text_dim"))
	_accept.text = "TRADE_UNACCEPT" if int(trade.offer.get("my_accepted", 0)) == 1 else "TRADE_ACCEPT"


func _fill(b: Button, item: Dictionary) -> void:
	b.alignment = HORIZONTAL_ALIGNMENT_LEFT
	b.custom_minimum_size = Vector2(196, 24)
	if item.is_empty():
		b.text = ""
		return
	var t := inventory.template(item["item_entry"])
	var count := " ×%d" % item["count"] if item["count"] > 1 else ""
	b.text = UiKit.shortened(t.get("name", tr("BAGS_LOADING_ITEM")), get_theme_default_font(), 136) + count
	b.tooltip_text = t.get("name", "")
	b.add_theme_color_override("font_color", BagsWindow.quality_color(int(t.get("quality", 1))))
	b.expand_icon = true
	b.add_theme_constant_override("icon_max_width", 20)
	if t.get("icon_key", "") != "":
		IconStore.give(t["icon_key"], b.set_button_icon)


## A slot of ours: items of the bags can be dropped on it.
class TradeSlot extends Button:
	var slot := 0
	var window: TradeWindow

	func _init() -> void:
		focus_mode = Control.FOCUS_NONE
		auto_translate_mode = Node.AUTO_TRANSLATE_MODE_DISABLED

	func _can_drop_data(_at: Vector2, data: Variant) -> bool:
		return typeof(data) == TYPE_DICTIONARY and data.has("from")

	func _drop_data(_at: Vector2, data: Variant) -> void:
		var item := window.inventory.item_at(data["from"].x, data["from"].y)
		if not item.is_empty():
			window.trade.put(slot, item["item_id"], item["count"])
