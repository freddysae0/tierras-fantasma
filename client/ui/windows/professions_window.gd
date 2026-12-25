class_name ProfessionsWindow
extends GameWindow
## Professions (K; 13): the ones we know with their skill, our vigor, and the
## recipes of the chosen one with what they need, to craft them.

const MAX_AT_ONCE := 20

var professions: ProfessionController
var inventory: InventoryState
var _selected := 0
var _vigor := UiKit.dynamic_label("Vigor")
var _known := UiKit.hbox(4)
var _title := UiKit.dynamic_label("Skill")
var _recipes := UiKit.vbox(4)
var _forget := UiKit.button("PROF_UNLEARN", _ask_unlearn, "Unlearn")
var _cancel := UiKit.button("COMMON_CANCEL", func() -> void: professions.cancel_craft(), "CancelCraft")


func _init() -> void:
	super("PROFESSIONS_TITLE", Vector2(440, 160))
	name = "ProfessionsWindow"


func setup(controller: ProfessionController, inv: InventoryState) -> void:
	professions = controller
	inventory = inv
	controller.changed.connect(_refresh)
	controller.work_changed.connect(func(_w: Dictionary) -> void: _refresh())
	inv.changed.connect(_refresh)


func _ready() -> void:
	super()
	body.add_child(_vigor)
	body.add_child(_known)
	body.add_child(_title)
	body.add_child(_recipes)
	body.add_child(_cancel)
	body.add_child(_forget)


func _on_open() -> void:
	_rebuild()


func _refresh() -> void:
	if visible:
		_rebuild()


## How many of an item we carry.
static func count_of(inv: InventoryState, item_id: int) -> int:
	var total := 0
	for at in inv.slots:
		if inv.slots[at]["item_id"] == item_id and not (at.x == 0 and at.y < InventoryState.BACKPACK_START):
			total += inv.slots[at]["count"]
	return total


## How many times a recipe can be made with what we carry.
func possible(recipe: Dictionary) -> int:
	var times := MAX_AT_ONCE
	for r in recipe["reagents"]:
		times = mini(times, count_of(inventory, int(r["item_id"])) / int(r["count"]))
	return times


func _rebuild() -> void:
	for child in _known.get_children() + _recipes.get_children():
		child.queue_free()
	if not professions.known.has(_selected):
		_selected = professions.known.keys()[0] if not professions.known.is_empty() else 0
	_vigor.text = tr("PROF_VIGOR").format({"n": professions.vigor, "max": professions.max_vigor})
	_vigor.visible = professions.max_vigor > 0
	_title.visible = _selected != 0
	_forget.visible = _selected != 0 and ProfessionController.profession(_selected).get("kind", "") != "SECONDARY"
	_cancel.visible = int(professions.working.get("recipe_id", 0)) != 0
	if _selected == 0:
		_known.add_child(UiKit.label("PROF_NONE"))
		return
	for id in professions.known:
		var entry := ProfessionController.profession(id)
		var b := UiKit.dynamic_button(ProfessionController.text_of(entry), func() -> void:
			_selected = id
			_rebuild())
		b.toggle_mode = true
		b.button_pressed = id == _selected
		b.expand_icon = true
		b.add_theme_constant_override("icon_max_width", 24)
		b.custom_minimum_size = Vector2(130, 32)
		IconStore.give(ProfessionController.icon_of(entry), b.set_button_icon)
		_known.add_child(b)
	var mine: Dictionary = professions.known[_selected]
	_title.text = "%s · %s %d/%d" % [ProfessionController.text_of(ProfessionController.profession(_selected)),
		ProfessionController.text_of(ProfessionController.rank(mine["rank"])), mine["skill"], mine["max_skill"]]
	var ours := ProfessionController.recipes_of(_selected).filter(func(r: Dictionary) -> bool: return professions.recipes.has(int(r["recipe_id"])))
	if ours.is_empty():
		_recipes.add_child(UiKit.label("PROF_NO_RECIPES"))
	for r in ours:
		_recipes.add_child(_recipe_row(r, mine["skill"]))


func _recipe_row(r: Dictionary, skill: int) -> Control:
	var row := UiKit.hbox()
	var t := inventory.template(int(r["result_item"]))
	var icon := TextureRect.new()
	icon.custom_minimum_size = Vector2(32, 32)
	icon.stretch_mode = TextureRect.STRETCH_KEEP_ASPECT_CENTERED
	if t.get("icon_key", "") != "":
		IconStore.give(t["icon_key"], icon.set_texture)
	row.add_child(icon)
	var texts := UiKit.vbox(0)
	texts.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	var title := UiKit.dynamic_label()
	title.text = t.get("name", tr("BAGS_LOADING_ITEM"))
	UiKit.color_text(title, UiTheme.on_paper(ProfessionController.recipe_token(r, skill)))
	texts.add_child(title)
	var needs: Array[String] = []
	for reagent in r["reagents"]:
		var item := inventory.template(int(reagent["item_id"]))
		needs.append("%s %d/%d" % [item.get("name", tr("BAGS_LOADING_ITEM")), count_of(inventory, int(reagent["item_id"])), int(reagent["count"])])
	if r.get("station", "") != "":
		needs.append(tr("PROF_STATION_" + r["station"]))
	var need := UiKit.dynamic_label()
	need.text = " · ".join(needs)
	need.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	need.custom_minimum_size.x = 230
	UiKit.color_text(need, UiTheme.on_paper("text_dim"))
	texts.add_child(need)
	row.add_child(texts)
	var times := possible(r)
	var one := UiKit.button("PROF_CRAFT", professions.craft.bind(int(r["recipe_id"]), 1), "Craft")
	one.disabled = times < 1 or not professions.working.is_empty()
	row.add_child(one)
	var all := UiKit.dynamic_button(tr("PROF_CRAFT_ALL").format({"n": times}), professions.craft.bind(int(r["recipe_id"]), times))
	all.disabled = times < 2 or not professions.working.is_empty()
	row.add_child(all)
	return row


func _ask_unlearn() -> void:
	var id := _selected
	var dialog := UiKit.question("PROF_UNLEARN", tr("PROF_UNLEARN_PROMPT").format({"name": ProfessionController.text_of(ProfessionController.profession(id))}))
	dialog.confirmed.connect(professions.unlearn.bind(id))
	add_child(dialog)
	dialog.popup_centered()
