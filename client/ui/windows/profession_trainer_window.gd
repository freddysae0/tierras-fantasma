class_name ProfessionTrainerWindow
extends GameWindow
## Who teaches a profession (13, R2-R7): learning it or its next rank, and its
## recipes. The server has no list for it: what each one teaches is game data,
## and the server decides if we can learn it.

var professions: ProfessionController
var inventory: InventoryState
var units: UnitState
var _npc := 0
var _entry := 0
var _list := UiKit.vbox(2)


func _init() -> void:
	super("PROF_TRAINER_TITLE", Vector2(340, 140))
	name = "ProfessionTrainerWindow"


func setup(controller: ProfessionController, inv: InventoryState, unit_state: UnitState) -> void:
	professions = controller
	inventory = inv
	units = unit_state
	controller.changed.connect(_refresh)
	inv.template_arrived.connect(func(_e: int) -> void: _refresh())


func _ready() -> void:
	super()
	body.add_child(_list)


func show_trainer(npc_guid: int, creature_entry: int) -> void:
	_npc = npc_guid
	_entry = creature_entry
	open()


func _on_open() -> void:
	_rebuild()


func _refresh() -> void:
	if visible:
		_rebuild()


func _rebuild() -> void:
	for child in _list.get_children():
		child.queue_free()
	var taught := ProfessionController.taught_by(_entry)
	if taught.is_empty():
		_list.add_child(UiKit.label("PROF_TRAINER_NOTHING"))
	for t in taught:
		_add_profession(int(t["profession_id"]), int(t["max_rank"]))


func _add_profession(id: int, max_rank: int) -> void:
	var entry := ProfessionController.profession(id)
	var mine: Dictionary = professions.known.get(id, {})
	var next := ProfessionController.rank(int(mine.get("rank", 0)) + 1)
	if not next.is_empty() and int(next["rank"]) <= max_rank:
		var needs := int(next["min_level_crafting" if entry["kind"] == "CRAFTING" else "min_level_gathering"])
		var b := _offer("%s (%s) · %s" % [ProfessionController.text_of(entry), ProfessionController.text_of(next), LootController.format_money(int(next["cost"]))],
			professions.learn.bind(_npc, id))
		if units.level < needs:
			b.disabled = true
			b.text += " · " + tr("TRAINER_LEVEL").format({"level": needs})
		elif int(mine.get("skill", 0)) < int(next["min_skill_to_learn"]):
			b.disabled = true
			b.text += " · " + tr("PROF_NEEDS_SKILL").format({"skill": int(next["min_skill_to_learn"])})
	if mine.is_empty():
		return
	for r in ProfessionController.recipes_of(id):
		if r["learned_from"] != "TRAINER" or professions.recipes.has(int(r["recipe_id"])):
			continue
		var item := inventory.template(int(r["result_item"]))
		var b := _offer("%s · %s" % [item.get("name", tr("BAGS_LOADING_ITEM")), LootController.format_money(int(r.get("trainer_cost", 0)))],
			professions.learn_recipe.bind(_npc, int(r["recipe_id"])))
		if int(mine["skill"]) < int(r["skill_required"]):
			b.disabled = true
			b.text += " · " + tr("PROF_NEEDS_SKILL").format({"skill": int(r["skill_required"])})


func _offer(text: String, on_pressed: Callable) -> Button:
	var b := UiKit.dynamic_button(text, on_pressed)
	b.alignment = HORIZONTAL_ALIGNMENT_LEFT
	_list.add_child(b)
	return b
