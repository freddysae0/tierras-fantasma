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
		var entry := UiKit.vbox(0)
		var row := UiKit.hbox()
		var text := UiKit.dynamic_label()
		text.size_flags_horizontal = Control.SIZE_EXPAND_FILL
		text.text = "%s%s" % [e["title"], (" · " + tr("QUEST_DONE")) if e["state"] == Opcodes.QuestState.QUEST_COMPLETE else ""]
		row.add_child(text)
		row.add_child(UiKit.button("QUEST_ABANDON", quests.abandon.bind(e["slot"])))
		entry.add_child(row)
		for line in QuestTracker.lines_of(quests, e["quest_id"]):
			var l := UiKit.dynamic_label()
			l.text = "   " + line
			l.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
			UiKit.color_text(l, UiTheme.on_paper("text_dim"))
			entry.add_child(l)
		_list.add_child(entry)
