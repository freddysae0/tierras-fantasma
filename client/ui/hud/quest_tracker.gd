class_name QuestTracker
extends PanelContainer
## The quests we are doing, under the minimap (as WoW's objective tracker): up
## to 8, with what is left of each one. The header folds it; a click on a
## quest opens the log.

signal log_requested

const MAX_QUESTS := 8
const WIDTH := 190
## Lines that fit between the minimap and the buttons at the bottom right.
const MAX_LINES := 12

var quests: QuestController
var folded := false
var _header := UiKit.dynamic_button("", _toggle)
var _list := UiKit.vbox(0)


func setup(controller: QuestController) -> void:
	quests = controller
	controller.log_changed.connect(_rebuild)
	_rebuild()


func _init() -> void:
	name = "QuestTracker"
	visible = false
	add_theme_stylebox_override("panel", UiTheme.panel_style())
	var box := UiKit.vbox(2)
	add_child(box)
	_header.alignment = HORIZONTAL_ALIGNMENT_LEFT
	_header.flat = true
	_header.add_theme_color_override("font_color", UiTheme.color("gold"))
	box.add_child(_header)
	box.add_child(_list)
	gui_input.connect(func(event: InputEvent) -> void:
		if event is InputEventMouseButton and event.pressed and event.button_index == MOUSE_BUTTON_LEFT:
			log_requested.emit()
			accept_event())


## The quests it shows: the newest, in the order they were taken.
func tracked() -> Array:
	return quests.log_entries.slice(maxi(0, quests.log_entries.size() - MAX_QUESTS))


## The lines under the title of a quest.
static func lines_of(quests: QuestController, quest_id: int) -> Array[String]:
	var state: int = quests.entry(quest_id).get("state", Opcodes.QuestState.QUEST_INCOMPLETE)
	if state == Opcodes.QuestState.QUEST_COMPLETE:
		return [TranslationServer.translate("TRACKER_TURN_IN")]
	if state == Opcodes.QuestState.QUEST_FAILED:
		return [TranslationServer.translate("TRACKER_FAILED")]
	var lines: Array[String] = []
	for o in quests.objectives_of(quest_id):
		var text: String = o["text"] if o["text"] != "" else String(TranslationServer.translate("TRACKER_PROGRESS"))
		lines.append("%s %s" % ["%d/%d" % [o["current"], o["required"]] if o["required"] > 0 else str(o["current"]), text])
	return lines


func _toggle() -> void:
	folded = not folded
	_rebuild()


func _rebuild() -> void:
	for child in _list.get_children():
		child.free()
	var shown := tracked()
	visible = not shown.is_empty()
	_header.text = "%s %s (%d)" % ["+" if folded else "-", tr("TRACKER_TITLE"), shown.size()]
	_list.visible = not folded
	if not folded:
		var room := MAX_LINES - shown.size()  # a title is always there
		for e in shown:
			_add_line(e["title"], UiTheme.color("success") if quests.is_complete(e["quest_id"]) else UiTheme.color("gold"), 0)
			var lines := lines_of(quests, e["quest_id"])
			if lines.size() > room:
				continue
			room -= lines.size()
			var done := quests.objectives_of(e["quest_id"])
			for i in lines.size():
				var finished: bool = quests.is_complete(e["quest_id"]) or i < done.size() and done[i]["done"]
				_add_line(lines[i], UiTheme.color("text_dim" if finished else "text"), 8)


## One line each: a longer text is cut with "…", and the log has all of it.
func _add_line(text: String, color: Color, indent: int) -> void:
	var row := MarginContainer.new()
	row.mouse_filter = Control.MOUSE_FILTER_IGNORE
	row.add_theme_constant_override("margin_left", indent)
	var l := UiKit.dynamic_label()
	l.text = UiKit.shortened(text, get_theme_default_font(), WIDTH - indent)
	l.custom_minimum_size.x = WIDTH - indent
	l.modulate = color
	row.add_child(l)
	_list.add_child(row)
