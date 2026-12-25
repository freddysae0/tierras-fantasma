class_name InventorySlotView
extends Panel
## One inventory slot: draws the item icon, the mark of its quality, stack
## count and the tooltip; handles drag and drop and right click.

## What each equipment slot is for (EQUIP_SLOT_*): the drawing of the empty ones.
const SHAPES := ["helmet", "amulet", "pauldron", "cloak", "tunic", "bracer", "glove", "belt", "pants", "boot", "ring", "ring",
	"trinket", "trinket", "sword", "shield", "bow"]

var address := Vector2i.ZERO
var hint_key := ""
var window: BagsWindow
var _item := {}
var _template := {}
# Canvas draw commands only retain the RID. Keep the texture alive between redraws.
var _icon: Texture2D
var _shape: Texture2D  # what goes in the empty slot
var _icon_key := ""
var _dragging := false
var _instance := {}
var _broken := false
## Item stat types (09): 1 attack, 2 defence, 3 energy, 4 health, 5 crit, 6 recovery.
const STAT_KEYS := {1: "ITEM_STAT_ATTACK", 2: "ITEM_STAT_DEFENSE", 3: "ITEM_STAT_ENERGY", 4: "ITEM_STAT_HEALTH",
	5: "ITEM_STAT_CRIT", 6: "ITEM_STAT_RECOVERY"}


## The slot [param at] of the windows; [param bags] answers for what is done with it.
static func make(bags: BagsWindow, at: Vector2i) -> InventorySlotView:
	var view := InventorySlotView.new()
	view.address = at
	view.window = bags
	view.hint_key = "EQUIP_SLOT_%d" % at.y if view._is_worn() else ""
	view.custom_minimum_size = Vector2(BagsWindow.SLOT_SIZE, BagsWindow.SLOT_SIZE)
	return view


## A small box of the sheet, for a number.
static func chip_style() -> StyleBoxFlat:
	var s: StyleBoxFlat = Ink.style(UiTheme.color("paper_field"), UiTheme.size("radius"), UiTheme.size("ink")).duplicate()
	s.content_margin_left = 7
	s.content_margin_right = 7
	return s


func _init() -> void:
	add_theme_stylebox_override("panel", StyleBoxEmpty.new())  # it draws itself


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


## Where the icon goes: inside the ink and the mark of its quality.
func icon_rect() -> Rect2:
	return Rect2(Vector2(3, 3), size - Vector2(6, 6))


func _draw() -> void:
	var whole := Rect2(Vector2.ZERO, size)
	var radius := UiTheme.size("radius")
	Ink.box(self, whole, UiTheme.color("paper_slot" if _item.is_empty() else "paper_field"), radius, 0.0)
	if _item.is_empty():
		if _shape == null and _is_worn():
			_shape = Ink.art("slot_" + SHAPES[address.y])
		if _shape != null:  # what goes here, as a mark left on the cloth
			var side := size.x * 0.6
			draw_texture_rect(_shape, Rect2((size - Vector2(side, side)) / 2, Vector2(side, side)), false, Color(0.45, 0.35, 0.3, 0.45))
		return
	var quality := int(_template.get("quality", 1))
	if _icon != null:
		draw_texture_rect(_icon, icon_rect(), false, UiTheme.color("error") if _broken else Color.WHITE)  # broken items in red (09)
	else:
		Ink.text(self, get_theme_default_font(), size / 2, String(_template.get("name", "?")).left(1), UiTheme.size("font"))
	_draw_quality(whole, quality)
	if int(_item.get("count", 1)) > 1:
		var font := get_theme_default_font()
		var width := font.get_string_size(str(_item["count"]), HORIZONTAL_ALIGNMENT_LEFT, -1, UiTheme.size("font_small")).x
		Ink.text(self, font, Vector2(size.x - 4 - width / 2, size.y - 8), str(_item["count"]), UiTheme.size("font_small"))


## A ring of its colour and a shape: triangle, diamond or star. Nobody has to
## tell green from blue to know which one is better.
func _draw_quality(whole: Rect2, quality: int) -> void:
	if quality < 2:
		return
	var color := UiTheme.color("quality_mark_%d" % clampi(quality, 2, 4))
	var ring := StyleBoxFlat.new()
	ring.draw_center = false
	ring.border_color = color
	ring.set_border_width_all(2)
	ring.set_corner_radius_all(UiTheme.size("radius") - 2)
	draw_style_box(ring, whole.grow(-2))
	var points := PackedVector2Array()
	var corners: int = [3, 4, 10][clampi(quality, 2, 4) - 2]
	for i in corners:
		points.append(Vector2(7, 7) + Vector2.from_angle(TAU * i / corners - PI / 2.0) * (2.8 if corners == 10 and i % 2 == 1 else 6.0))
	Ink.shape(self, points, color, 1.5)


func _is_worn() -> bool:
	return address.x == 0 and address.y < SHAPES.size()


## The label tied to an item: its name, in the colour of its quality, and the rest.
func _make_custom_tooltip(for_text: String) -> Object:
	if _item.is_empty() or _template.is_empty():
		return null
	var box := UiKit.vbox(2)
	var lines := for_text.split("\n", true, 1)
	var title := UiKit.dynamic_label("ItemName")
	title.text = lines[0]
	UiTheme.style_title(title)
	UiKit.color_text(title, BagsWindow.quality_color(int(_template.get("quality", 1)), true))
	box.add_child(title)
	if lines.size() > 1:
		var rest := UiKit.dynamic_label()
		rest.text = lines[1]
		UiKit.color_text(rest, UiTheme.color("ink"))
		box.add_child(rest)
	return box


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
	var preview := TextureRect.new()
	preview.texture = _icon
	preview.size = icon_rect().size
	set_drag_preview(preview)
	_dragging = true
	Audio.play("item_pick")
	return {"from": address}


func _can_drop_data(_at: Vector2, data: Variant) -> bool:
	return typeof(data) == TYPE_DICTIONARY and data.has("from")


func _drop_data(_at: Vector2, data: Variant) -> void:
	var was_worn: bool = data["from"].x == 0 and data["from"].y < SHAPES.size()
	if not _is_worn() and not was_worn:  # putting it on or off has its own sound
		Audio.play("item_drop")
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
