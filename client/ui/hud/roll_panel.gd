class_name RollPanel
extends VBoxContainer
## The rolls that wait for our answer, between the frames of the group and the
## chat: what it is, the time left and need, greed or pass. As many as fit;
## the others wait their turn, and we say how many.

const WIDTH := 236
const ICON := 30
const TIME_HEIGHT := 4
const GAP := 2
const BOTTOM := -GameWindow.BOTTOM_HUD - GAP
## [choice, name of its button].
const CHOICES := [[Opcodes.LootRollChoice.LOOT_ROLL_NEED, "Need"], [Opcodes.LootRollChoice.LOOT_ROLL_GREED, "Greed"], [Opcodes.LootRollChoice.LOOT_ROLL_PASS, "Pass"]]

var rolls: LootRolls
var inventory: InventoryState
var _above: Control  # what ends where we may begin
var _more := UiKit.dynamic_label("More")


func _init() -> void:
	name = "RollPanel"
	visible = false
	mouse_filter = Control.MOUSE_FILTER_IGNORE
	add_theme_constant_override("separation", GAP)
	set_anchors_preset(Control.PRESET_BOTTOM_LEFT)
	grow_vertical = Control.GROW_DIRECTION_BEGIN
	offset_left = 8
	offset_bottom = BOTTOM


## Most of the time it is out of the tree, where nobody else would free it.
func _notification(what: int) -> void:
	if what == NOTIFICATION_PREDELETE and _more.get_parent() == null:
		_more.free()


func setup(controller: LootRolls, items: InventoryState, above: Control) -> void:
	rolls = controller
	inventory = items
	_above = above
	rolls.changed.connect(_rebuild)
	above.resized.connect(_rebuild)
	items.template_arrived.connect(func(_entry: int) -> void: _rebuild())
	_rebuild()


func row_of(roll_id: int) -> Control:
	return get_node_or_null("Roll_%d" % roll_id)


## Every frame: the time goes by.
func refresh() -> void:
	rolls.poll()
	if not visible:
		return
	for roll: Dictionary in rolls.waiting():
		var row := row_of(roll["roll_id"])
		if row != null:
			(row.find_child("Time", true, false) as Label).text = _time_text(roll)
			(row.find_child("TimeBar", true, false) as Control).queue_redraw()


func _rebuild() -> void:
	for child in get_children():
		remove_child(child)
		if child != _more:
			child.queue_free()  # maybe it is the button being pressed
	var waiting := rolls.waiting()
	visible = not waiting.is_empty()
	if not visible:
		return
	var rows := waiting.map(_row)
	var fit := _how_many_fit(rows)
	for i in rows.size():
		if i < fit:
			add_child(rows[i])
		else:
			rows[i].free()
	if fit < rows.size():
		_more.text = tr("LOOT_ROLL_MORE").format({"n": rows.size() - fit})
		add_child(UiKit.backed(_more))
		_more.size_flags_horizontal = Control.SIZE_SHRINK_BEGIN
	# As small as what it has, and always from the same line up.
	offset_right = offset_left
	offset_top = BOTTOM
	offset_bottom = BOTTOM


## At least one, even with the screen full.
func _how_many_fit(rows: Array) -> int:
	var row_height: float = _height_of(rows[0]) + GAP
	var room := get_viewport_rect().size.y + BOTTOM - _above.get_rect().end.y - GAP
	if rows.size() * row_height <= room:
		return rows.size()
	return maxi(1, floori((room - _height_of(UiKit.backed(_more)) - GAP) / row_height))


## Out of the tree there is no theme to measure with.
func _height_of(control: Control) -> float:
	add_child(control)
	var height := control.get_combined_minimum_size().y
	remove_child(control)
	return height


func _row(roll: Dictionary) -> Control:
	var row := PanelContainer.new()
	row.name = "Roll_%d" % roll["roll_id"]
	row.custom_minimum_size.x = WIDTH
	row.add_theme_stylebox_override("panel", UiTheme.panel_style())
	var columns := UiKit.hbox(4)
	row.add_child(columns)
	var t := inventory.template(roll["entry"])
	var icon := TextureRect.new()
	icon.name = "Icon"
	icon.custom_minimum_size = Vector2(ICON, ICON)
	icon.expand_mode = TextureRect.EXPAND_IGNORE_SIZE
	icon.stretch_mode = TextureRect.STRETCH_KEEP_ASPECT_CENTERED
	IconStore.give(t.get("icon_key", ""), icon.set_texture)
	columns.add_child(icon)
	var lines := UiKit.vbox(1)
	lines.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	columns.add_child(lines)
	lines.add_child(_heading(roll, t))
	var bar := Control.new()
	bar.name = "TimeBar"
	bar.custom_minimum_size.y = TIME_HEIGHT
	bar.mouse_filter = Control.MOUSE_FILTER_IGNORE
	bar.draw.connect(func() -> void:
		var left: float = clampf((roll["until"] - rolls.now.call()) / float(maxi(1, roll["timeout_ms"])), 0.0, 1.0)
		bar.draw_rect(Rect2(Vector2.ZERO, bar.size), UiTheme.color("ink"))
		bar.draw_rect(Rect2(Vector2.ZERO, Vector2(bar.size.x * left, bar.size.y)), UiTheme.color("gold")))
	lines.add_child(bar)
	var buttons := UiKit.hbox(2)
	for choice in CHOICES:
		var b := UiKit.button(Opcodes.LootRollChoice.find_key(choice[0]), rolls.choose.bind(roll["roll_id"], choice[0]), choice[1])
		b.size_flags_horizontal = Control.SIZE_EXPAND_FILL
		b.add_theme_font_size_override("font_size", UiTheme.size("font_small"))
		if choice[0] == Opcodes.LootRollChoice.LOOT_ROLL_NEED and roll["can_need"] == 0:
			b.disabled = true
			b.tooltip_text = "LOOT_ROLL_CANNOT_NEED"
		buttons.add_child(b)
	lines.add_child(buttons)
	return row


## The name, as long as fits, and the seconds.
func _heading(roll: Dictionary, t: Dictionary) -> Control:
	var heading := UiKit.hbox(4)
	var item := UiKit.dynamic_label("Item")
	var whole: String = t.get("name", tr("BAGS_LOADING_ITEM"))
	var count := " ×%d" % roll["count"] if roll["count"] > 1 else ""
	var small := UiTheme.size("font_small")
	var font := get_theme_default_font()
	var room := WIDTH - ICON - 56.0 - font.get_string_size(count, HORIZONTAL_ALIGNMENT_LEFT, -1, small).x
	item.text = UiKit.shortened(whole, font, room, small) + count
	item.tooltip_text = whole + count
	item.mouse_filter = Control.MOUSE_FILTER_PASS
	item.add_theme_font_size_override("font_size", small)
	item.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	UiKit.color_text(item, BagsWindow.quality_color(int(t.get("quality", 1))))
	heading.add_child(item)
	var time := UiKit.dynamic_label("Time")
	time.text = _time_text(roll)
	time.add_theme_font_size_override("font_size", small)
	heading.add_child(time)
	return heading


func _time_text(roll: Dictionary) -> String:
	return tr("LOOT_ROLL_SECONDS").format({"n": rolls.seconds_left(roll)})
