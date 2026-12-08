class_name InventorySlotView
extends Panel
## One inventory slot: draws the item (provisional icon: a square in the
## quality colour with the initial, until the icons are exported), the stack
## count and the tooltip; handles drag and drop and right click.

var address := Vector2i.ZERO
var hint_key := ""
var window: BagsWindow
var _item := {}
var _template := {}
var _dragging := false


func show_item(item: Dictionary, inventory: InventoryState) -> void:
	_item = item
	_template = inventory.template(item["entry"]) if not item.is_empty() else {}
	tooltip_text = _tooltip() if not item.is_empty() else (tr(hint_key) if hint_key != "" else "")
	queue_redraw()


func _draw() -> void:
	if _item.is_empty():
		return
	var color := BagsWindow.quality_color(int(_template.get("quality", 1)))
	var icon_path := "res://assets/icons/%s.png" % _template.get("icon", "")
	if ResourceLoader.exists(icon_path):
		draw_texture_rect(load(icon_path), Rect2(Vector2(1, 1), size - Vector2(2, 2)), false)
		draw_rect(Rect2(Vector2(1, 1), size - Vector2(2, 2)), color, false, 1.0)
		if int(_item.get("count", 1)) > 1:
			draw_string(get_theme_default_font(), Vector2(0, size.y - 3), str(_item["count"]), HORIZONTAL_ALIGNMENT_RIGHT, size.x - 3, UiTheme.size("font_small"), Color.WHITE)
		return
	draw_rect(Rect2(Vector2(3, 3), size - Vector2(6, 6)), color.darkened(0.6))
	draw_rect(Rect2(Vector2(3, 3), size - Vector2(6, 6)), color, false, 1.0)
	var font := get_theme_default_font()
	var letter: String = String(_template.get("name", "?")).left(1)
	draw_string(font, Vector2(0, size.y / 2 + 4), letter, HORIZONTAL_ALIGNMENT_CENTER, size.x, UiTheme.size("font"), color)
	if int(_item.get("count", 1)) > 1:
		draw_string(font, Vector2(0, size.y - 3), str(_item["count"]), HORIZONTAL_ALIGNMENT_RIGHT, size.x - 3, UiTheme.size("font_small"), Color.WHITE)


func _tooltip() -> String:
	if _template.is_empty():
		return tr("BAGS_LOADING_ITEM")
	var lines: Array[String] = [_template["name"]]
	if int(_template["armor"]) > 0:
		lines.append(tr("ITEM_ARMOR").format({"value": _template["armor"]}))
	if int(_template["damage_max"]) > 0:
		lines.append(tr("ITEM_DAMAGE").format({"min": _template["damage_min"], "max": _template["damage_max"],
			"speed": "%.1f" % (_template["delay_ms"] / 1000.0)}))
	for s in _template["stats"]:
		lines.append(tr("ITEM_STAT").format({"value": s["value"], "stat": tr("STAT_%s" % Opcodes.StatType.find_key(s["stat"]))}))
	if int(_item.get("max_durability", 0)) > 0:
		lines.append(tr("ITEM_DURABILITY").format({"value": _item["durability"], "max": _item["max_durability"]}))
	if int(_template["required_level"]) > 1:
		lines.append(tr("ITEM_REQUIRED_LEVEL").format({"level": _template["required_level"]}))
	if String(_template["description"]) != "":
		lines.append("\"%s\"" % _template["description"])
	return "\n".join(lines)


func _get_drag_data(_at: Vector2) -> Variant:
	if _item.is_empty():
		return null
	var preview := ColorRect.new()
	preview.color = BagsWindow.quality_color(int(_template.get("quality", 1))).darkened(0.4)
	preview.size = Vector2(20, 20)
	set_drag_preview(preview)
	_dragging = true
	return {"from": address}


func _can_drop_data(_at: Vector2, data: Variant) -> bool:
	return typeof(data) == TYPE_DICTIONARY and data.has("from")


func _drop_data(_at: Vector2, data: Variant) -> void:
	if Input.is_key_pressed(KEY_SHIFT) and int(window.inventory.item_at(data["from"].x, data["from"].y).get("count", 1)) > 1:
		var count := int(window.inventory.item_at(data["from"].x, data["from"].y)["count"]) / 2
		window.inventory.split(data["from"], address, count)
	else:
		window.inventory.move(data["from"], address)


func _notification(what: int) -> void:
	# Dropped outside any slot: destroy (with confirmation when needed).
	if what == NOTIFICATION_DRAG_END and _dragging:
		_dragging = false
		if not get_viewport().gui_is_drag_successful() and not _item.is_empty():
			window.ask_destroy(address)


func _gui_input(event: InputEvent) -> void:
	if event is InputEventMouseButton and event.pressed and event.button_index == MOUSE_BUTTON_RIGHT:
		window.inventory.use_slot(address)
		accept_event()
