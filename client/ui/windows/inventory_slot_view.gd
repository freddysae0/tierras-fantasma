class_name InventorySlotView
extends Panel
## One inventory slot: draws the item icon, quality border, stack
## count and the tooltip; handles drag and drop and right click.

var address := Vector2i.ZERO
var hint_key := ""
var window: BagsWindow
var _item := {}
var _template := {}
# Canvas draw commands only retain the RID. Keep the texture alive between redraws.
var _icon: Texture2D
var _icon_key := ""
var _dragging := false
var _instance := {}
var _broken := false
## Item stat types (09): 1 attack, 2 defence, 3 energy, 4 health, 5 crit, 6 recovery.
const STAT_KEYS := {1: "ITEM_STAT_ATTACK", 2: "ITEM_STAT_DEFENSE", 3: "ITEM_STAT_ENERGY", 4: "ITEM_STAT_HEALTH",
	5: "ITEM_STAT_CRIT", 6: "ITEM_STAT_RECOVERY"}


func show_item(item: Dictionary, inventory: InventoryState) -> void:
	_item = item
	_template = inventory.template(item["item_id"]) if not item.is_empty() else {}
	_icon = null
	_icon_key = _template.get("icon_key", "")
	if _icon_key != "":
		IconStore.give(_icon_key, _show_icon.bind(_icon_key))
	_instance = inventory.instance(item["item_guid"]) if not item.is_empty() else {}
	_broken = not item.is_empty() and inventory.is_broken(item["item_guid"])
	tooltip_text = describe(_template, _instance, _broken) if not item.is_empty() else (tr(hint_key) if hint_key != "" else "")
	queue_redraw()


## The icon may arrive when the slot already has another item.
func _show_icon(icon: Texture2D, icon_key: String) -> void:
	if icon_key == _icon_key:
		_icon = icon
		queue_redraw()


## Where the icon goes: inside the quality border.
func icon_rect() -> Rect2:
	return Rect2(Vector2.ONE, size - Vector2(2, 2))


func _draw() -> void:
	if _item.is_empty():
		return
	var color := BagsWindow.quality_color(int(_template.get("quality", 1)))
	if _icon != null:
		var tint := UiTheme.color("error") if _broken else Color.WHITE  # broken items in red (09)
		draw_texture_rect(_icon, icon_rect(), false, tint)
		draw_rect(Rect2(Vector2.ZERO, size), color, false, 1.0)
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


## What there is to know of an item. Also of one we do not carry yet (rewards).
static func describe(template: Dictionary, instance: Dictionary = {}, broken: bool = false) -> String:
	var say := func(key: String) -> String: return TranslationServer.translate(key)
	if template.is_empty():
		return say.call("BAGS_LOADING_ITEM")
	var lines: Array[String] = [template["name"]]
	if int(template["armor"]) > 0:
		lines.append(say.call("ITEM_ARMOR").format({"value": template["armor"]}))
	if int(template["damage_max"]) > 0:
		lines.append(say.call("ITEM_DAMAGE").format({"min": template["damage_min"], "max": template["damage_max"],
			"speed": UiKit.decimal(int(template["weapon_speed_ms"]) / 1000.0, 1)}))
	for s in template["stats"]:
		lines.append(say.call("ITEM_STAT").format({"value": s["value"], "stat": say.call(STAT_KEYS.get(int(s["type"]), "ITEM_STAT_ATTACK"))}))
	var max_durability := int(instance.get("max_durability", 0))
	if max_durability > 0:
		lines.append(say.call("ITEM_BROKEN") if broken else say.call("ITEM_DURABILITY").format({"value": instance["durability"], "max": max_durability}))
	if int(template["required_level"]) > 1:
		lines.append(say.call("ITEM_REQUIRED_LEVEL").format({"level": template["required_level"]}))
	if String(template["description"]) != "":
		lines.append("\"%s\"" % template["description"])
	return "
".join(lines)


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
		window.use(address)
		accept_event()
