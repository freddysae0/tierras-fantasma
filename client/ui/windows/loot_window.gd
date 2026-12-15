class_name LootWindow
extends GameWindow
## Loot window (12): the money and the items left on a corpse. Click an item
## to take it; "Take all" takes everything that fits. Closing releases it.

var loot_controller: LootController
var inventory: InventoryState
var _list := UiKit.vbox(2)


func _init() -> void:
	super("LOOT_TITLE", Vector2(220, 120))
	name = "LootWindow"


func setup(controller: LootController, inv: InventoryState) -> void:
	loot_controller = controller
	inventory = inv
	controller.opened.connect(func(_l: Dictionary) -> void:
		open()
		_rebuild())
	controller.changed.connect(func(_l: Dictionary) -> void: _rebuild())
	controller.closed.connect(func() -> void: visible = false)
	inv.template_arrived.connect(func(_e: int) -> void:
		if visible:
			_rebuild())


func _ready() -> void:
	super()
	body.add_child(_list)
	body.add_child(UiKit.button("LOOT_TAKE_ALL", func() -> void: loot_controller.take_all(), "TakeAll"))


func close() -> void:
	super()
	loot_controller.release()


func _rebuild() -> void:
	for child in _list.get_children():
		child.queue_free()
	var loot := loot_controller.loot
	if loot.is_empty():
		return
	if loot["money"] > 0:
		_list.add_child(UiKit.dynamic_button(LootController.format_money(loot["money"]), loot_controller.take_money))
	for item in loot["items"]:
		var t := inventory.template(item["entry"])
		var text: String = t.get("name", tr("BAGS_LOADING_ITEM"))
		if item["count"] > 1:
			text += " ×%d" % item["count"]
		var b := UiKit.dynamic_button(text, loot_controller.take.bind(item["loot_slot"]))
		b.alignment = HORIZONTAL_ALIGNMENT_LEFT
		# The name, not the whole button: the icon keeps its colours.
		for state in ["font_color", "font_hover_color", "font_pressed_color"]:
			b.add_theme_color_override(state, BagsWindow.quality_color(int(t.get("quality", 1))))
		var icon_path := "res://assets/icons/%s.png" % t.get("icon_key", "")
		if ResourceLoader.exists(icon_path):
			b.icon = load(icon_path)
			b.expand_icon = false
		_list.add_child(b)
	if loot["money"] == 0 and loot["items"].is_empty():
		_list.add_child(UiKit.label("LOOT_EMPTY"))
