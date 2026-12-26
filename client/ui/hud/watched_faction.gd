class_name WatchedFaction
extends PanelContainer
## The faction we are watching (16): how far we are from its next tier. Under
## the minimap, only while there is one.

const WIDTH := 150.0
const HEIGHT := 5.0

var quests: QuestController
var _text := UiKit.dynamic_label("Text")
var _bar := ProgressBar.new()


func setup(controller: QuestController) -> void:
	quests = controller
	name = "WatchedFaction"
	visible = false
	var box := UiTheme.window_style()
	box.set_border_width_all(0)
	box.set_content_margin_all(UiTheme.size("padding"))
	add_theme_stylebox_override("panel", box)
	mouse_filter = Control.MOUSE_FILTER_IGNORE
	var column := UiKit.vbox(2)
	column.add_child(_text)
	_bar.custom_minimum_size = Vector2(WIDTH, HEIGHT)
	_bar.show_percentage = false
	for part: Array in [["background", "bar_back"], ["fill", "gold"]]:
		var flat := StyleBoxFlat.new()
		flat.bg_color = UiTheme.color(part[1])
		flat.set_corner_radius_all(2)
		_bar.add_theme_stylebox_override(part[0], flat)
	column.add_child(_bar)
	add_child(column)
	quests.reputation_changed.connect(refresh)
	refresh()


func refresh() -> void:
	var id := quests.watched_faction
	visible = id != 0 and quests.reputation.has(id)
	if not visible:
		return
	var progress := FameWindow.progress_of(quests.reputation[id])
	_text.text = tr("FAME_WATCHED").format({"name": QuestController.faction(id).get("name", ""), "tier": FameWindow.tier_of(quests.reputation[id])["name"],
		"n": progress[0], "of": progress[1]})
	_bar.max_value = progress[1]
	_bar.value = progress[0]
