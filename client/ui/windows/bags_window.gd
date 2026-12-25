class_name BagsWindow
extends GameWindow
## Character equipment and backpack (I). Drag an item onto another slot to
## move it (or swap, or stack); right click equips or takes off; drag it out
## of the window to destroy it (asks first if it is uncommon or better).
## Every change is a request: the slots show what the server answers.

const SLOT_SIZE := 34  # an icon (32) and its border
const EQUIPMENT_ORDER: Array[int] = [0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16]
const QUALITY_TOKENS := ["text_dim", "text", "success", "faction_seal", "power_mana"]

var inventory: InventoryState
var economy: EconomyController  # to sell while a vendor is open (11)
var trade_window: TradeWindow  # to offer while trading (11)
var _money := UiKit.dynamic_label("Money")
var _equipment := GridContainer.new()
var _backpack := GridContainer.new()
var _slot_views := {}  # Vector2i -> InventorySlotView


func _init() -> void:
	super("BAGS_TITLE", Vector2(300, 220))
	name = "BagsWindow"


func setup(state: InventoryState) -> void:
	inventory = state
	inventory.changed.connect(func() -> void:
		if visible:  # opening it refreshes it
			_refresh())


func _ready() -> void:
	super()
	var columns := UiKit.hbox(12)
	body.add_child(columns)
	var left := UiKit.vbox(2)
	left.add_child(UiKit.label("BAGS_EQUIPMENT"))
	_equipment.columns = 3
	left.add_child(_equipment)
	columns.add_child(left)
	var right := UiKit.vbox(2)
	right.add_child(UiKit.label("BAGS_BACKPACK"))
	_backpack.columns = 4
	right.add_child(_backpack)
	columns.add_child(right)
	for slot in EQUIPMENT_ORDER:
		_add_slot(_equipment, Vector2i(0, slot), "EQUIP_SLOT_%d" % slot)
	for i in InventoryState.BACKPACK_SIZE:
		_add_slot(_backpack, Vector2i(0, InventoryState.BACKPACK_START + i), "")
	UiKit.color_text(_money, UiTheme.color("gold"))
	right.add_child(_money)


func _add_slot(parent: Container, at: Vector2i, hint_key: String) -> void:
	var view := InventorySlotView.new()
	view.address = at
	view.hint_key = hint_key
	view.window = self
	view.custom_minimum_size = Vector2(SLOT_SIZE, SLOT_SIZE)
	parent.add_child(view)
	_slot_views[at] = view


func _on_open() -> void:
	_refresh()


func _refresh() -> void:
	if inventory == null:
		return
	for at in _slot_views:
		_slot_views[at].show_item(inventory.item_at(at.x, at.y), inventory)
	_money.text = LootController.format_money(economy.money) if economy != null else ""


func _process(_delta: float) -> void:
	if visible and economy != null:
		_money.text = LootController.format_money(economy.money)


## Right click: offer it in the open trade, sell to the open vendor, or equip / take off.
func use(at: Vector2i) -> void:
	var item := inventory.item_at(at.x, at.y)
	var carried := not item.is_empty() and not (at.x == 0 and at.y < InventoryState.EQUIPMENT_SLOTS)
	if trade_window != null and trade_window.visible and carried:
		trade_window.add_item(item)
	elif economy != null and economy.is_vendor_open() and carried:
		economy.sell(item["item_id"], item["count"])
	else:
		inventory.use_slot(at)


func ask_destroy(at: Vector2i) -> void:
	if not inventory.needs_destroy_confirm(at):
		inventory.destroy(at, false)
		return
	var item := inventory.item_at(at.x, at.y)
	var dialog := UiKit.question("BAGS_DESTROY_TITLE",
		tr("BAGS_DESTROY_PROMPT").format({"name": inventory.template(item["item_id"]).get("name", "?")}))
	dialog.confirmed.connect(func() -> void: inventory.destroy(at, true))
	add_child(dialog)
	dialog.popup_centered()


static func quality_color(quality: int) -> Color:
	return UiTheme.color(QUALITY_TOKENS[clampi(quality, 0, QUALITY_TOKENS.size() - 1)])
