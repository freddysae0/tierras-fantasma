class_name DungeonWindow
extends GameWindow
## A dungeon (25): at its entrance, what it is and the button to go in;
## inside, its bosses and the way out. At the entrance it opens by itself.

var dungeon: DungeonController
var _title := UiKit.dynamic_label("DungeonName")
var _text := UiKit.dynamic_label("Text")
var _bosses := UiKit.vbox(2)
var _status := UiKit.label("", "Status")
var _enter := UiKit.button("DUNGEON_ENTER", func() -> void: dungeon.enter(), "Enter")
var _reset := UiKit.button("DUNGEON_RESET", _ask_reset, "Reset")
var _leave := UiKit.button("DUNGEON_LEAVE", func() -> void: dungeon.leave(), "Leave")


func _init() -> void:
	super("DUNGEON_TITLE", Vector2(320, 120))
	name = "DungeonWindow"


func setup(controller: DungeonController) -> void:
	dungeon = controller
	controller.offered.connect(func(_f: Dictionary) -> void:
		UiKit.show_status(_status, "", false)
		_refresh()
		open())
	controller.offer_ended.connect(func() -> void:
		if not controller.is_inside():
			close())
	controller.state_changed.connect(func(state: Dictionary) -> void:
		UiKit.show_status(_status, "", false)
		_refresh()
		if state.is_empty() or visible and controller.killed() == 0:
			close())  # we have just gone in, or out
	controller.result.connect(func(key: String, ok: bool) -> void:
		UiKit.show_status(_status, "" if ok else key, not ok))


func _ready() -> void:
	super()
	UiTheme.style_title(_title)
	body.add_child(_title)
	_text.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	_text.custom_minimum_size = Vector2(300, 0)
	body.add_child(_text)
	body.add_child(_bosses)
	_status.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	body.add_child(_status)
	for b in [_enter, _reset, _leave]:
		body.add_child(b)


func _on_open() -> void:
	_refresh()


func _refresh() -> void:
	for child in _bosses.get_children():
		child.queue_free()
	var inside := dungeon.is_inside()
	var offer := dungeon.offer
	_enter.visible = not inside and not offer.is_empty()
	_reset.visible = _enter.visible and offer["bosses_killed"] > 0 and offer["players_inside"] == 0
	_leave.visible = inside
	_text.visible = true
	if inside:
		_title.text = dungeon.state["name"]
		_text.text = tr("DUNGEON_GROUP_SIZE").format({"n": dungeon.state["group_size"]})
		for b in dungeon.state["bosses"]:
			var l := UiKit.dynamic_label()
			l.text = "%s %s" % ["×" if b["killed"] == 1 else "·", b["name"]]
			if b["killed"] == 1:
				l.text += " · " + tr("DUNGEON_BOSS_KILLED")
				UiKit.color_text(l, UiTheme.on_paper("text_dim"))
			_bosses.add_child(l)
	elif not offer.is_empty():
		_title.text = offer["name"]
		var lines: Array[String] = [offer["description"], "", tr("DUNGEON_LEVELS").format({"levels": PlacesState.level_range(offer["min_level"], offer["max_level"])}),
			tr("DUNGEON_BOSSES").format({"killed": offer["bosses_killed"], "total": offer["bosses_total"]})]
		if offer["players_inside"] > 0:
			lines.append(tr("DUNGEON_INSIDE").format({"n": offer["players_inside"]}))
		_text.text = "\n".join(lines)
	else:
		_title.text = ""
		_text.text = tr("DUNGEON_NONE")


func _ask_reset() -> void:
	var dialog := UiKit.question("DUNGEON_RESET", tr("DUNGEON_RESET_PROMPT").format({"name": dungeon.offer["name"]}))
	dialog.confirmed.connect(dungeon.reset)
	add_child(dialog)
	dialog.popup_centered()
