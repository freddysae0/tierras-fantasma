class_name QuestLogWindow
extends GameWindow
## Quest log (L): the quests we carry (up to 20), their progress and an
## "Abandon" button per quest.

var quests: QuestController
var _list := UiKit.vbox(2)


func _init() -> void:
	super("QUESTLOG_TITLE", Vector2(300, 160))
	name = "QuestLogWindow"


func setup(controller: QuestController) -> void:
	quests = controller
	controller.log_changed.connect(_rebuild)


func _ready() -> void:
	super()
	body.add_child(_list)


func _on_open() -> void:
	_rebuild()


func _rebuild() -> void:
	for child in _list.get_children():
		child.queue_free()
	if quests == null or quests.log_entries.is_empty():
		_list.add_child(UiKit.label("QUESTLOG_EMPTY"))
		return
	for e in quests.log_entries:
		var row := UiKit.hbox()
		var text := UiKit.dynamic_label()
		text.size_flags_horizontal = Control.SIZE_EXPAND_FILL
		var progress: Array[String] = []
		for k in 4:
			if e["progress%d" % k] > 0:
				progress.append(str(e["progress%d" % k]))
		text.text = "%s%s%s" % [e["title"], (" · " + tr("QUEST_DONE")) if e["state"] == Opcodes.QuestState.QUEST_COMPLETE else "",
			(" · " + " / ".join(progress)) if not progress.is_empty() else ""]
		row.add_child(text)
		row.add_child(UiKit.button("QUEST_ABANDON", quests.abandon.bind(e["slot"])))
		_list.add_child(row)
