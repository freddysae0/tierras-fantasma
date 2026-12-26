class_name LootWindow
extends GameWindow
## Loot window (12): the money and the items left on a corpse. Click an item
## to take it; "Take all" takes everything that fits. Closing releases it.
## What is being rolled for waits, and the master looter says who gets the rest.

var loot_controller: LootController
var inventory: InventoryState
## func(guid: int) -> String: the name of a player.
var name_of: Callable = func(_guid: int) -> String: return ""
## To whom the master looter gives something.
var candidates_menu := PopupMenu.new()
var _giving := -1  # the slot the menu is about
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
	candidates_menu.auto_translate_mode = Node.AUTO_TRANSLATE_MODE_DISABLED  # names
	candidates_menu.index_pressed.connect(func(i: int) -> void: loot_controller.give(_giving, candidates_menu.get_item_metadata(i)))
	add_child(candidates_menu)
	body.add_child(UiKit.button("LOOT_TAKE_ALL", func() -> void: loot_controller.take_all(), "TakeAll"))


func close() -> void:
	super()
	candidates_menu.hide()
	loot_controller.release()


func _ask_who(loot_slot: int) -> void:
	_giving = loot_slot
	candidates_menu.clear()
	for candidate in loot_controller.loot["master"]["candidates"]:
		candidates_menu.add_item(name_of.call(candidate["guid"]))
		candidates_menu.set_item_metadata(-1, candidate["guid"])
	candidates_menu.reset_size()
	candidates_menu.position = Vector2i(get_global_mouse_position())
	candidates_menu.popup()


func _rebuild() -> void:
	for child in _list.get_children():
		_list.remove_child(child)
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
		var rolling: bool = item.get("state", 0) == Opcodes.LootSlotState.LOOT_SLOT_ROLLING
		var ours_to_give: bool = item.get("state", 0) == Opcodes.LootSlotState.LOOT_SLOT_AVAILABLE and loot_controller.is_ours_to_give(int(t.get("quality", 0)))
		if rolling:
			text += " · " + tr("LOOT_BEING_ROLLED")
		elif ours_to_give:
			text += " · " + tr("LOOT_GIVE_TO")
		var b := UiKit.dynamic_button(text, (_ask_who if ours_to_give else loot_controller.take).bind(item["loot_slot"]))
		b.name = "Item_%d" % item["loot_slot"]
		b.disabled = rolling
		b.alignment = HORIZONTAL_ALIGNMENT_LEFT
		# The name, not the whole button: the icon keeps its colours.
		UiKit.color_text(b, BagsWindow.quality_color(int(t.get("quality", 1))))
		b.expand_icon = false
		IconStore.give(t.get("icon_key", ""), b.set_button_icon)
		_list.add_child(b)
	if loot["money"] == 0 and loot["items"].is_empty():
		_list.add_child(UiKit.label("LOOT_EMPTY"))
