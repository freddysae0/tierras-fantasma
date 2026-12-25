class_name BagsWindow
extends GameWindow
## The backpack (I): a sack with a big mouth and eyes that follow the mouse.
## Drag an item onto another slot to move it (or swap, or stack); right click
## equips it; drag it out of the windows to destroy it (asks first if it is
## uncommon or better). What is worn is in the character sheet, with the same
## slots. Every change is a request: the slots show what the server answers.

const SLOT_SIZE := 38  # an icon (32) and its border
const COLUMNS := 4
const NECK := 78  # the part of the sack over its mouth: to drag it
const QUALITY_TOKENS := ["text_dim", "text", "success", "faction_seal", "quality_epic"]
const EYES: Array[Vector2] = [Vector2(115, 40), Vector2(173, 40)]
const EYE := Vector2(14, 17)
const LOOK := 6.0  # how far the pupils go
const BLINK_EVERY := 4.0
const BLINK_TIME := 0.14

var inventory: InventoryState
var economy: EconomyController  # to sell while a vendor is open (11)
var trade_window: TradeWindow  # to offer while trading (11)
var _money := UiKit.dynamic_label("Money")
var _room := UiKit.dynamic_label("Room")
var _backpack := GridContainer.new()
var _slot_views := {}  # Vector2i -> InventorySlotView
var _look := Vector2.ZERO
var _blinking := false
var _clock := 0.0


func _init() -> void:
	super("BAGS_TITLE", Vector2(288, 376))
	name = "BagsWindow"
	var sack := StyleBoxTexture.new()
	sack.texture = Ink.art("sack")
	sack.content_margin_left = 44
	sack.content_margin_right = 44
	sack.content_margin_top = 8
	sack.content_margin_bottom = 27
	add_theme_stylebox_override("panel", sack)


func setup(state: InventoryState) -> void:
	inventory = state
	inventory.changed.connect(func() -> void:
		if visible:  # opening it refreshes it
			_refresh())


func _ready() -> void:
	super()
	_bar.custom_minimum_size.y = NECK
	(_bar.get_node("Title") as Label).text = ""  # its name is in the mouth
	var mouth := MarginContainer.new()
	mouth.add_theme_constant_override("margin_top", 14)
	body.add_child(mouth)
	_backpack.columns = COLUMNS
	_backpack.size_flags_horizontal = Control.SIZE_SHRINK_CENTER
	for gap in ["h_separation", "v_separation"]:
		_backpack.add_theme_constant_override(gap, 5)
	mouth.add_child(_backpack)
	for i in InventoryState.BACKPACK_SIZE:
		var at := Vector2i(0, InventoryState.BACKPACK_START + i)
		_slot_views[at] = InventorySlotView.make(self, at)
		_backpack.add_child(_slot_views[at])
	var row := UiKit.hbox()
	row.alignment = BoxContainer.ALIGNMENT_CENTER
	var named := UiKit.label("BAGS_BACKPACK")
	UiTheme.style_title(named)
	UiKit.color_text(named, UiTheme.color("vellum"))
	UiKit.color_text(_room, UiTheme.color("gold"))
	for l: Label in [named, _room]:
		row.add_child(UiKit.inked(l))
	body.add_child(row)
	var purse := PanelContainer.new()
	var leather := InventorySlotView.chip_style()
	leather.content_margin_top = 3
	leather.content_margin_bottom = 3
	purse.add_theme_stylebox_override("panel", leather)
	_money.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	purse.add_child(_money)
	footer.add_child(purse)
	footer.visible = true


## To the right of the character sheet, so both can be open.
func _home_x(screen_width: float) -> float:
	return screen_width / 2.0 + 57.0


func _on_open() -> void:
	_refresh()


func _refresh() -> void:
	if inventory == null:
		return
	var used := 0
	for at in _slot_views:
		var item := inventory.item_at(at.x, at.y)
		used += int(not item.is_empty())
		_slot_views[at].show_item(item, inventory)
	_room.text = "%d / %d" % [used, InventoryState.BACKPACK_SIZE]
	_money.text = LootController.format_money(economy.money) if economy != null else ""


func _process(delta: float) -> void:
	if not visible:
		return
	if economy != null:
		_money.text = LootController.format_money(economy.money)
	_clock += delta
	var blinking := fmod(_clock, BLINK_EVERY) > BLINK_EVERY - BLINK_TIME
	var way := get_local_mouse_position() - (EYES[0] + EYES[1]) / 2.0
	var look := (way / 30.0).limit_length(1.0) * LOOK
	if blinking != _blinking or look.distance_to(_look) > 0.4:
		_blinking = blinking
		_look = look
		queue_redraw()


func _draw() -> void:
	var ink := UiTheme.color("ink")
	for eye in EYES:
		if _blinking:
			draw_arc(eye, EYE.x, 0.15 * PI, 0.85 * PI, 16, ink, 3.0, true)
			continue
		draw_set_transform(eye, 0.0, Vector2(1.0, EYE.y / EYE.x))
		draw_circle(Vector2.ZERO, EYE.x + 1.5, ink, true, -1.0, true)
		draw_circle(Vector2.ZERO, EYE.x - 1.5, Color.WHITE, true, -1.0, true)
		draw_set_transform(Vector2.ZERO)
		draw_circle(eye + _look, 6.5, ink, true, -1.0, true)
		draw_circle(eye + _look + Vector2(2, -2.5), 2.0, Color.WHITE, true, -1.0, true)


## Right click: offer it in the open trade, sell to the open vendor, or equip / take off.
func use(at: Vector2i) -> void:
	var item := inventory.item_at(at.x, at.y)
	var carried := not item.is_empty() and not (at.x == 0 and at.y < InventoryState.EQUIPMENT_SLOTS)
	if trade_window != null and trade_window.visible and carried:
		trade_window.add_item(item)
	elif economy != null and economy.is_vendor_open() and carried:
		economy.sell(item["item_id"], item["count"])
	else:
		inventory.use_slot(at)


func ask_destroy(at: Vector2i) -> void:
	if not inventory.needs_destroy_confirm(at):
		inventory.destroy(at, false)
		return
	var item := inventory.item_at(at.x, at.y)
	var dialog := UiKit.question("BAGS_DESTROY_TITLE",
		tr("BAGS_DESTROY_PROMPT").format({"name": inventory.template(item["item_id"]).get("name", "?")}))
	dialog.confirmed.connect(func() -> void: inventory.destroy(at, true))
	get_parent().add_child(dialog)  # the sack may be closed
	dialog.popup_centered()


## The colour of the name of an item; [param paper]: written on vellum.
static func quality_color(quality: int, paper := false) -> Color:
	var token: String = QUALITY_TOKENS[clampi(quality, 0, QUALITY_TOKENS.size() - 1)]
	return UiTheme.on_paper(token) if paper else UiTheme.color(token)
