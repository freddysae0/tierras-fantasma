class_name QuestWindow
extends GameWindow
## Quest giver dialogue (16): the list of quests, a quest's details with
## "Accept", and the reward offer with the item to choose. The story scrolls;
## the reward and the buttons stay under it, always in sight.

var quests: QuestController
var inventory: InventoryState
var _npc := 0
var _text := UiKit.dynamic_label("Text")
var _quests := UiKit.vbox(2)
var _rewards := QuestRewards.new()
var _buttons := UiKit.hbox()


func _init() -> void:
	super("QUEST_TITLE", Vector2(360, 0))
	name = "QuestWindow"


func setup(controller: QuestController, inv: InventoryState) -> void:
	quests = controller
	inventory = inv
	_rewards.setup(inv)
	controller.list_opened.connect(_show_list)
	controller.details_opened.connect(_show_details)
	controller.reward_offered.connect(_show_reward)
	controller.log_changed.connect(func() -> void: pass)


func _ready() -> void:
	super()
	_text.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	_text.custom_minimum_size = Vector2(330, 0)
	body_limit = 150.0
	body.add_child(_text)
	body.add_child(_quests)
	footer.add_child(_rewards)
	footer.add_child(_buttons)


func _clear() -> void:
	for child in _quests.get_children() + _buttons.get_children():
		child.queue_free()
	footer.visible = false


func _show_list(f: Dictionary) -> void:
	_npc = f["npc_guid"]
	open()
	_clear()
	_text.text = f["greeting"]
	for q in f["quests"]:
		var m := QuestController.marker(q["status"])
		var b := UiKit.dynamic_button(("%s  " % m[0] if not m.is_empty() else "") + q["title"], quests.open_quest.bind(_npc, q))
		b.alignment = HORIZONTAL_ALIGNMENT_LEFT
		_quests.add_child(b)


func _show_details(f: Dictionary) -> void:
	_npc = f["npc_guid"]
	open()
	_clear()
	var lines: Array[String] = ["[%d] %s" % [f["quest_level"], f["title"]], "", f["details"], "", f["objectives_text"]]
	for o in f["objectives"]:
		lines.append("- %s" % o["text"])
	_text.text = "\n".join(lines)
	_rewards.show_rewards(f, false)
	_add_button(UiKit.button("QUEST_ACCEPT", func() -> void:
		quests.accept(_npc, f["quest_id"])
		close(), "Accept"))
	_add_button(UiKit.button("COMMON_BACK", close, "Decline"))
	footer.visible = true


func _show_reward(f: Dictionary) -> void:
	_npc = f["npc_guid"]
	open()
	_clear()
	_text.text = f["completion_text"]
	var complete := UiKit.button("QUEST_COMPLETE", func() -> void:
		quests.choose_reward(_npc, f["quest_id"], maxi(_rewards.picked(), 0))
		close(), "Complete")
	_add_button(complete)
	_rewards.show_rewards(f, true)
	complete.disabled = not _rewards.to_choose().is_empty() and _rewards.picked() == -1
	_rewards.chosen.connect(func(_index: int) -> void: complete.disabled = false, CONNECT_ONE_SHOT)
	footer.visible = true


func _add_button(b: Button) -> void:
	b.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	_buttons.add_child(b)
