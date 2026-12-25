class_name CharacterWindow
extends GameWindow
## Character sheet (C): who we are, what we wear around our own figure, and the
## stats the server sends (03-atributos-y-recursos.md). The slots are the ones
## of the backpack: they are dragged from one window to the other.

const LEFT: Array[int] = [0, 1, 2, 3, 4, 5]
const RIGHT: Array[int] = [6, 7, 8, 9, 10, 11]
const BELOW: Array[int] = [14, 15, 16, 12, 13]
const GAP := 4
const STATS_WIDTH := 124.0
const HERO_SCALE := 0.88  # of the height of the picture

var state: UnitState
var bags: BagsWindow
## Gives the view of our character in the world, or null.
var find_player := Callable()
var _header := UiKit.dynamic_label("Header")
var _stats := GridContainer.new()
var _slot_views := {}  # Vector2i -> InventorySlotView
var _picture := Control.new()
var _hero: Node2D


func _init() -> void:
	super("CHARACTER_TITLE", Vector2(240, 200))
	name = "CharacterWindow"


func setup(unit_state: UnitState) -> void:
	state = unit_state
	state.stats_changed.connect(_refresh)
	state.xp_changed.connect(_refresh)


## The inventory arrives after setup; [param bags_window] knows what to do with a slot.
func setup_inventory(bags_window: BagsWindow) -> void:
	bags = bags_window
	for view: InventorySlotView in _slot_views.values():
		view.window = bags
	bags.inventory.changed.connect(func() -> void:
		if visible:  # opening it refreshes it
			_refresh_slots())


func _ready() -> void:
	super()
	_header.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	_header.size_flags_vertical = Control.SIZE_SHRINK_CENTER
	_header.mouse_filter = Control.MOUSE_FILTER_PASS
	UiKit.color_text(_header, UiTheme.on_paper("text_dim"))
	_bar.add_child(_header)
	_bar.move_child(_header, 1)
	var title: Label = _bar.get_node("Title")
	title.size_flags_horizontal = Control.SIZE_FILL
	title.auto_translate_mode = Node.AUTO_TRANSLATE_MODE_DISABLED  # the name
	var row := UiKit.hbox(GAP * 2)
	body.add_child(row)
	row.add_child(_column(LEFT, UiKit.vbox(GAP)))
	var middle := UiKit.vbox(GAP)
	middle.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	_picture.name = "Picture"
	_picture.size_flags_vertical = Control.SIZE_EXPAND_FILL
	_build_picture()
	middle.add_child(_picture)
	var below := _column(BELOW, UiKit.hbox(GAP))
	below.alignment = BoxContainer.ALIGNMENT_CENTER
	middle.add_child(below)
	row.add_child(middle)
	row.add_child(_column(RIGHT, UiKit.vbox(GAP)))
	_stats.columns = 3
	for gap in ["h_separation", "v_separation"]:
		_stats.add_theme_constant_override(gap, GAP)
	body.add_child(_stats)


func _column(slots: Array[int], box: BoxContainer) -> BoxContainer:
	for slot in slots:
		var at := Vector2i(0, slot)
		_slot_views[at] = InventorySlotView.make(bags, at)
		box.add_child(_slot_views[at])
	return box


## Our figure on a hill. The box cuts what goes out of it.
func _build_picture() -> void:
	var cut := Panel.new()
	cut.add_theme_stylebox_override("panel", Ink.style(UiTheme.color("portrait_sky"), UiTheme.size("radius")))
	cut.clip_children = CanvasItem.CLIP_CHILDREN_AND_DRAW
	cut.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_picture.add_child(UiKit.full_rect(cut))
	var hill := Control.new()
	hill.name = "Hill"
	hill.mouse_filter = Control.MOUSE_FILTER_IGNORE
	hill.draw.connect(func() -> void:
		var radius := hill.size.x * 0.9
		var top := Vector2(hill.size.x / 2.0, hill.size.y * 0.72 + radius)
		hill.draw_circle(top, radius, UiTheme.color("portrait_ground"), true, -1.0, true)
		Ink.ring(hill, top, radius, -PI, 0.0, UiTheme.color("ink"), 2.0))
	hill.resized.connect(_place_hero)
	cut.add_child(UiKit.full_rect(hill))
	var frame := Panel.new()
	frame.add_theme_stylebox_override("panel", Ink.style(Color.TRANSPARENT, UiTheme.size("radius"), UiTheme.size("ink")))
	frame.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_picture.add_child(UiKit.full_rect(frame))


## To the left of the backpack, so both can be open.
func _home_x(screen_width: float) -> float:
	return screen_width / 2.0 + 45.0 - size.x


func _on_open() -> void:
	if Game.world != null:
		Game.world.send_fields(Opcodes.CMSG_REQUEST_STATS, {})
	_show_hero()
	_refresh_slots()
	_refresh()


func _show_hero() -> void:
	if _hero != null:
		_hero.queue_free()
	var player: EntityView = find_player.call() if find_player.is_valid() else null
	_hero = player.portrait() if player != null else null
	if _hero != null:
		_picture.find_child("Hill", true, false).add_child(_hero)
		_place_hero()


func _place_hero() -> void:
	var puppet := _hero as Puppet
	if puppet == null:
		return
	puppet.show_pose()
	var zoom := _picture.size.y * HERO_SCALE / puppet.body_size.y
	puppet.scale = Vector2(zoom, zoom)
	puppet.position = Vector2(_picture.size.x / 2.0, _picture.size.y * 0.93)


func _refresh_slots() -> void:
	if bags == null or bags.inventory == null:
		return
	for at: Vector2i in _slot_views:
		_slot_views[at].show_item(bags.inventory.item_at(at.x, at.y), bags.inventory)


func _refresh() -> void:
	var c: Dictionary = Game.session.get("character", {})
	(_bar.get_node("Title") as Label).text = c.get("name", "")
	_header.text = tr("CHAR_ROW").format({"level": state.level,
		"race": GameData.race(c.get("race_id", 1)).get("name", ""), "class": GameData.klass(c.get("class_id", 1)).get("name", "")})
	for child in _stats.get_children():
		child.queue_free()
	if state.stats.is_empty():
		return
	# SMSG_UNIT_STATS (03): 5 primaries in the order strength, agility,
	# stamina, intellect, spirit; percentages already in %.
	var names := ["STAT_STRENGTH", "STAT_AGILITY", "STAT_STAMINA", "STAT_INTELLECT", "STAT_SPIRIT"]
	for i in mini(names.size(), state.stats["stats"].size()):
		var s: Dictionary = state.stats["stats"][i]
		_row(names[i], str(s["total"]) + ("" if s["total"] == s["base"] else " (%d)" % s["base"]))
	_row("STAT_HEALTH", str(state.stats["max_health"]))
	_row("STAT_ATTACK_POWER", str(state.stats["attack_power"]))
	_row("STAT_SPELL_POWER", str(state.stats["spell_power"]))
	_row("STAT_ARMOR", str(state.stats["armor"]))
	_row("STAT_CRIT", UiKit.decimal(state.stats["crit_melee"], 1) + " %")
	_row("STAT_DODGE", UiKit.decimal(state.stats["dodge"], 1) + " %")
	var snail := TextureRect.new()  # who lives in the margins of the book
	snail.texture = Ink.art("snail")
	snail.expand_mode = TextureRect.EXPAND_IGNORE_SIZE
	snail.stretch_mode = TextureRect.STRETCH_KEEP_ASPECT_CENTERED
	_stats.add_child(snail)


func _row(key: String, value: String) -> void:
	var chip := PanelContainer.new()
	chip.add_theme_stylebox_override("panel", InventorySlotView.chip_style())
	chip.custom_minimum_size.x = STATS_WIDTH
	var row := UiKit.hbox(GAP)
	var what := UiKit.label(key)
	what.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	UiKit.color_text(what, UiTheme.on_paper("text_dim"))
	row.add_child(what)
	var v := UiKit.dynamic_label()
	v.text = value
	v.horizontal_alignment = HORIZONTAL_ALIGNMENT_RIGHT
	row.add_child(v)
	chip.add_child(row)
	_stats.add_child(chip)
