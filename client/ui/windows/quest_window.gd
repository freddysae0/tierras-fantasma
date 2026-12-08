class_name QuestWindow
extends GameWindow
## Quest giver dialogue (16): the list of quests, a quest's details with
## "Accept", and the reward offer with the item to choose.

var quests: QuestController
var inventory: InventoryState
var _npc := 0
var _text := UiKit.dynamic_label("Text")
var _buttons := UiKit.vbox(2)


func _init() -> void:
	super("QUEST_TITLE", Vector2(320, 200))
	name = "QuestWindow"


func setup(controller: QuestController, inv: InventoryState) -> void:
	quests = controller
	inventory = inv
	controller.list_opened.connect(_show_list)
	controller.details_opened.connect(_show_details)
	controller.reward_offered.connect(_show_reward)
	controller.log_changed.connect(func() -> void: pass)


func _ready() -> void:
	super()
	_text.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	_text.custom_minimum_size = Vector2(300, 0)
	body.add_child(_text)
	body.add_child(_buttons)


func _clear() -> void:
	for child in _buttons.get_children():
		child.queue_free()


func _show_list(f: Dictionary) -> void:
	_npc = f["npc_guid"]
	open()
	_clear()
	_text.text = f["greeting"]
	for q in f["quests"]:
		var m := QuestController.marker(q["status"])
		var b := UiKit.dynamic_button(("%s  " % m[0] if not m.is_empty() else "") + q["title"], quests.open_quest.bind(_npc, q))
		b.alignment = HORIZONTAL_ALIGNMENT_LEFT
		_buttons.add_child(b)


func _show_details(f: Dictionary) -> void:
	_npc = f["npc_guid"]
	open()
	_clear()
	var lines: Array[String] = ["[%d] %s" % [f["quest_level"], f["title"]], "", f["details"], "", f["objectives_text"]]
	for o in f["objectives"]:
		lines.append("- %s" % o["text"])
	lines.append(_rewards_text(f))
	_text.text = "\n".join(lines)
	_buttons.add_child(UiKit.button("QUEST_ACCEPT", func() -> void:
		quests.accept(_npc, f["quest_id"])
		close(), "Accept"))
	_buttons.add_child(UiKit.button("COMMON_BACK", close, "Decline"))


func _show_reward(f: Dictionary) -> void:
	_npc = f["npc_guid"]
	open()
	_clear()
	_text.text = "%s\n%s" % [f["completion_text"], _rewards_text(f)]
	var choices: Array = f["reward_items"].filter(func(i: Dictionary) -> bool: return i["choice"] == 1)
	if choices.is_empty():
		_buttons.add_child(UiKit.button("QUEST_COMPLETE", func() -> void:
			quests.choose_reward(_npc, f["quest_id"], 0)
			close(), "Complete"))
	else:
		for index in choices.size():
			var t := inventory.template(choices[index]["item_id"])
			var b := UiKit.dynamic_button(tr("QUEST_CHOOSE").format({"item": t.get("name", "…")}), func() -> void:
				quests.choose_reward(_npc, f["quest_id"], index)
				close())
			_buttons.add_child(b)


func _rewards_text(f: Dictionary) -> String:
	var parts: Array[String] = []
	if f["reward_xp"] > 0:
		parts.append(tr("QUEST_REWARD_XP").format({"xp": f["reward_xp"]}))
	if f["reward_money"] > 0:
		parts.append(LootController.format_money(f["reward_money"]))
	for i in f["reward_items"]:
		var t := inventory.template(i["item_id"])
		parts.append("%s ×%d%s" % [t.get("name", "…"), i["count"], (" (" + tr("QUEST_TO_CHOOSE") + ")") if i["choice"] == 1 else ""])
	return "" if parts.is_empty() else "\n" + tr("QUEST_REWARDS") + " " + ", ".join(parts)
