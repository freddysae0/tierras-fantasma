class_name QuestRewards
extends PanelContainer
## What a quest gives, apart from its story: the money, the experience and
## the items, always in the same place and always in sight (as in WoW). The
## player decides with a look, without reading.

## Index of the item the player has picked, among those to choose.
signal chosen(index: int)

const COLUMNS := 2

var inventory: InventoryState
var _fields := {}
var _can_choose := false
var _picked := -1
var _money := UiKit.dynamic_label("RewardMoney")
var _xp := UiKit.dynamic_label("RewardXp")
var _items := UiKit.vbox(3)


func _init() -> void:
	name = "QuestRewards"
	theme = UiTheme.build()  # dark on the vellum: the eye goes there
	var style := UiTheme.panel_style("gold")
	style.bg_color = UiTheme.color("bar_back")
	add_theme_stylebox_override("panel", style)


func _ready() -> void:
	var box := UiKit.vbox(3)
	add_child(box)
	var top := UiKit.hbox(10)
	var title := UiKit.label("QUEST_REWARDS")
	UiKit.color_text(title, UiTheme.color("gold"))
	UiTheme.style_title(title)
	title.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	top.add_child(title)
	top.add_child(_xp)
	_money.add_theme_font_size_override("font_size", UiTheme.size("font_title"))
	top.add_child(_money)
	box.add_child(top)
	box.add_child(_items)


func setup(inv: InventoryState) -> void:
	inventory = inv
	inventory.template_arrived.connect(func(entry: int) -> void:
		if _fields.get("reward_items", []).any(func(i: Dictionary) -> bool: return i["item_id"] == entry):
			_rebuild_items())


## `can_choose`: when turning in. Before that, the items are only shown.
func show_rewards(fields: Dictionary, can_choose: bool) -> void:
	_fields = fields
	_can_choose = can_choose
	_picked = -1
	_money.text = LootController.format_money(fields["reward_money"])
	_money.visible = fields["reward_money"] > 0
	_xp.text = tr("QUEST_REWARD_XP").format({"xp": fields["reward_xp"]})
	_xp.visible = fields["reward_xp"] > 0
	visible = _money.visible or _xp.visible or not fields["reward_items"].is_empty()
	_rebuild_items()
	if can_choose and to_choose().size() == 1:
		pick(0)


func to_choose() -> Array:
	return _fields.get("reward_items", []).filter(func(i: Dictionary) -> bool: return i["choice"] == 1)


func picked() -> int:
	return _picked


func pick(index: int) -> void:
	_picked = index
	_rebuild_items()
	chosen.emit(index)


func _rebuild_items() -> void:
	for child in _items.get_children():
		_items.remove_child(child)
		child.queue_free()
	var sure: Array = _fields["reward_items"].filter(func(i: Dictionary) -> bool: return i["choice"] != 1)
	_add_group("QUEST_REWARDS_SURE", sure, false)
	_add_group("QUEST_REWARDS_CHOICE" if _can_choose else "QUEST_REWARDS_CHOICE_LATER", to_choose(), _can_choose)


func _add_group(title_key: String, items: Array, pickable: bool) -> void:
	if items.is_empty():
		return
	_items.add_child(UiKit.label(title_key))
	var grid := GridContainer.new()
	grid.columns = COLUMNS
	for index in items.size():
		grid.add_child(_tile(items[index], index, pickable))
	_items.add_child(grid)


## The styles come from here: the tile is not in the tree yet.
func _tile(item: Dictionary, index: int, pickable: bool) -> Button:
	var t := inventory.template(item["item_id"])
	var text: String = t.get("name", tr("BAGS_LOADING_ITEM"))
	if item["count"] > 1:
		text += " ×%d" % item["count"]
	var b := UiKit.dynamic_button(text, pick.bind(index) if pickable else func() -> void: pass)
	b.alignment = HORIZONTAL_ALIGNMENT_LEFT
	b.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	b.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	b.tooltip_text = InventorySlotView.describe(t)
	UiKit.color_text(b, BagsWindow.quality_color(int(t.get("quality", 1))))
	IconStore.give(t.get("icon_key", ""), b.set_button_icon)
	if not pickable:  # nothing to press: it does not light up either
		b.focus_mode = Control.FOCUS_NONE
		for state in ["hover", "pressed"]:
			b.add_theme_stylebox_override(state, get_theme_stylebox("normal", "Button"))
	elif index == _picked:
		var style := get_theme_stylebox("normal", "Button").duplicate() as StyleBoxFlat
		style.border_color = UiTheme.color("gold")
		for state in ["normal", "hover", "pressed"]:
			b.add_theme_stylebox_override(state, style)
	return b
