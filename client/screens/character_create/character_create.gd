extends Control
## Character creation (provisional, no art), laid out as in WoW: the races of
## the Seal on the left, those of the Veil on the right; classes, appearance
## and name in the middle with the character turning.

const SELECT := "res://screens/character_select/character_select.tscn"

var controller: CharacterCreateController
var _preview: CharacterPuppet
var _race_buttons := {}
var _class_buttons := {}
var _slot_labels := {}
var _faction: Label
var _lore: Label
var _name: LineEdit
var _status: Label


func _ready() -> void:
	controller = CharacterCreateController.new(Game.world)
	controller.log_event = Log.info
	_build()
	controller.changed.connect(_refresh)
	controller.status_changed.connect(func(key: String, is_error: bool) -> void: UiKit.show_status(_status, key, is_error))
	controller.created.connect(func(_guid: int) -> void: Game.change_screen(SELECT))
	_refresh()
	if await Game.take_shot("character_create"):
		Game.change_screen(SELECT)


func _refresh() -> void:
	_preview.setup(controller.race_id, controller.appearance.merged({"class_id": controller.class_id}))
	for id in _race_buttons:
		_race_buttons[id].button_pressed = id == controller.race_id
	for id in _class_buttons:
		var b: Button = _class_buttons[id]
		var reason := GameData.class_reason(controller.race_id, id)
		b.disabled = not GameData.is_allowed(controller.race_id, id)
		b.button_pressed = id == controller.class_id
		b.tooltip_text = reason if reason != "" else tr("CREATE_CLASS_NOT_ALLOWED").format({
			"race": GameData.race(controller.race_id)["name_plural"], "class": GameData.klass(id)["name"]})
	for slot in _slot_labels:
		_slot_labels[slot].text = "%s %d/%d" % [tr("CREATE_SLOT_" + slot.to_upper()), int(controller.appearance[slot]) + 1,
			GameData.appearance_options(controller.race_id, slot)]
	var faction := GameData.faction_of(controller.race_id)
	_faction.text = GameData.faction_name(faction)
	_faction.modulate = UiKit.FACTION_COLORS.get(faction, Color.WHITE)
	_lore.text = tr("CREATE_LORE_%s" % GameData.race(controller.race_id)["code"].to_upper())


func _build() -> void:
	var root := UiKit.full_rect(MarginContainer.new())
	for side in ["left", "right", "top", "bottom"]:
		root.add_theme_constant_override("margin_" + side, 12)
	add_child(root)
	var columns := UiKit.hbox(12)
	root.add_child(columns)
	columns.add_child(_race_column(GameData.FACTION_SEAL, "SealRaces"))

	var middle := UiKit.vbox(6)
	middle.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	columns.add_child(middle)
	_faction = UiKit.dynamic_label("Faction")
	_faction.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	middle.add_child(_faction)
	_lore = UiKit.dynamic_label("Lore")
	_lore.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	_lore.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	middle.add_child(_lore)
	var stage := Control.new()
	stage.custom_minimum_size = Vector2(0, 150)
	stage.size_flags_vertical = Control.SIZE_EXPAND_FILL
	middle.add_child(stage)
	_preview = CharacterPuppet.new()
	_preview.spin = true
	_preview.scale = Vector2(3, 3)
	stage.resized.connect(func() -> void: _preview.position = Vector2(stage.size.x / 2, stage.size.y * 0.9))
	stage.add_child(_preview)

	var classes := HFlowContainer.new()
	classes.name = "Classes"
	classes.alignment = FlowContainer.ALIGNMENT_CENTER
	for entry in GameData.classes():
		var id := int(entry["class_id"])
		var b := UiKit.dynamic_button(entry["name"], controller.set_class.bind(id))
		b.toggle_mode = true
		_class_buttons[id] = b
		classes.add_child(b)
	middle.add_child(classes)

	var looks := GridContainer.new()
	looks.name = "Appearance"
	looks.columns = 6
	for slot in GameData.APPEARANCE_SLOTS:
		looks.add_child(UiKit.dynamic_button("<", controller.step_appearance.bind(slot, -1)))
		var l := UiKit.dynamic_label()
		l.custom_minimum_size = Vector2(120, 0)
		l.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
		_slot_labels[slot] = l
		looks.add_child(l)
		looks.add_child(UiKit.dynamic_button(">", controller.step_appearance.bind(slot, 1)))
	var looks_center := CenterContainer.new()
	looks_center.add_child(looks)
	middle.add_child(looks_center)

	var bottom := UiKit.hbox()
	bottom.alignment = BoxContainer.ALIGNMENT_CENTER
	bottom.add_child(UiKit.button("CREATE_RANDOM", func() -> void: controller.randomize_appearance(), "Random"))
	_name = LineEdit.new()
	_name.name = "Name"
	_name.placeholder_text = "CREATE_NAME"
	_name.max_length = CharacterCreateController.NAME_MAX
	_name.custom_minimum_size = Vector2(160, 0)
	_name.text_submitted.connect(func(text: String) -> void: controller.create(text))
	bottom.add_child(_name)
	bottom.add_child(UiKit.button("CREATE_SUBMIT", func() -> void: controller.create(_name.text), "Submit"))
	bottom.add_child(UiKit.button("COMMON_BACK", func() -> void: Game.change_screen(SELECT), "Back"))
	middle.add_child(bottom)
	_status = UiKit.label("", "Status")
	_status.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	middle.add_child(_status)

	columns.add_child(_race_column(GameData.FACTION_VEIL, "VeilRaces"))


func _race_column(faction: int, node_name: String) -> VBoxContainer:
	var column := UiKit.vbox(4)
	column.name = node_name
	column.custom_minimum_size = Vector2(130, 0)
	var title := UiKit.dynamic_label()
	title.text = GameData.faction_name(faction)
	title.modulate = UiKit.FACTION_COLORS[faction]
	column.add_child(title)
	for r in GameData.races_of_faction(faction):
		var id := int(r["race_id"])
		var b := UiKit.dynamic_button(r["name_plural"], controller.set_race.bind(id))
		b.toggle_mode = true
		_race_buttons[id] = b
		column.add_child(b)
	return column
