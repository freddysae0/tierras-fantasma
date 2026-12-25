class_name AchievementsWindow
extends GameWindow
## Achievements (Y; 20): by category, with their points, the date of the ones
## we have and the progress of the rest.

var achievements: AchievementController
var _category := 0
var _points := UiKit.dynamic_label("Points")
var _categories := UiKit.vbox(2)
var _list := UiKit.vbox(6)


func _init() -> void:
	super("ACHIEVEMENTS_TITLE", Vector2(520, 220))
	name = "AchievementsWindow"


func setup(controller: AchievementController) -> void:
	achievements = controller
	controller.changed.connect(func() -> void:
		if visible:
			_rebuild())


func _ready() -> void:
	super()
	UiKit.color_text(_points, UiTheme.on_paper("gold"))
	body.add_child(_points)
	var columns := UiKit.hbox(12)
	_categories.custom_minimum_size.x = 110
	columns.add_child(_categories)
	var scroll := ScrollContainer.new()
	scroll.custom_minimum_size = Vector2(390, 280)
	scroll.horizontal_scroll_mode = ScrollContainer.SCROLL_MODE_DISABLED
	_list.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	scroll.add_child(_list)
	columns.add_child(scroll)
	body.add_child(columns)


func _on_open() -> void:
	_rebuild()


func _rebuild() -> void:
	for child in _categories.get_children() + _list.get_children():
		child.queue_free()
	_points.text = tr("ACHIEVEMENTS_POINTS").format({"n": achievements.points})
	var categories: Array = AchievementController.data()["categories"].duplicate()
	categories.sort_custom(func(a: Dictionary, b: Dictionary) -> bool: return a["order"] < b["order"])
	if _category == 0 and not categories.is_empty():
		_category = int(categories[0]["id"])
	for c in categories:
		var b := UiKit.dynamic_button(c["name"], func() -> void:
			_category = int(c["id"])
			_rebuild())
		b.toggle_mode = true
		b.button_pressed = int(c["id"]) == _category
		_categories.add_child(b)
	var of_it: Array = AchievementController.data()["achievements"].filter(func(a: Dictionary) -> bool: return int(a["category_id"]) == _category)
	of_it.sort_custom(func(a: Dictionary, b: Dictionary) -> bool:
		return achievements.done.has(int(a["id"])) and not achievements.done.has(int(b["id"])))
	for a in of_it:
		_list.add_child(_row(a))


func _row(a: Dictionary) -> Control:
	var done := achievements.done.has(int(a["id"]))
	var row := UiKit.hbox()
	var icon := TextureRect.new()
	icon.custom_minimum_size = Vector2(32, 32)
	icon.stretch_mode = TextureRect.STRETCH_KEEP_ASPECT_CENTERED
	icon.modulate = Color.WHITE if done else Color(0.35, 0.35, 0.35)
	IconStore.give("icon.trophy", icon.set_texture)
	row.add_child(icon)
	var texts := UiKit.vbox(0)
	texts.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	var title := UiKit.dynamic_label()
	title.text = "%s · %s" % [a["name"], tr("ACHIEVEMENTS_VALUE").format({"n": int(a["points"])})]
	UiKit.color_text(title, UiTheme.on_paper("gold" if done else "text"))
	texts.add_child(title)
	var lines: Array[String] = [a["description"]]
	if done:
		var date := Time.get_datetime_dict_from_unix_time(achievements.done[int(a["id"])])
		lines.append(tr("ACHIEVEMENTS_DONE").format({"date": "%02d/%02d/%d" % [date["day"], date["month"], date["year"]]}))
	else:
		for c in achievements.criteria_of(a):
			lines.append("%s: %d/%d" % [c["text"], c["current"], c["needed"]])
	var text := UiKit.dynamic_label()
	text.text = "\n".join(lines)
	text.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	UiKit.color_text(text, UiTheme.on_paper("text_dim"))
	texts.add_child(text)
	row.add_child(texts)
	return row
