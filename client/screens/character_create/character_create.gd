extends Control
## Character creation, laid out as in WoW: the races of the Seal on the left,
## under its sky, those of the Veil on the right, in its night; in the middle
## its portrait, with its look at both sides and how it is seen in the world;
## classes and name below. All of it is in a sheet of the base size, in the middle.

const SELECT := "res://screens/character_select/character_select.tscn"
const SHEET := Vector2(960, 540)
const NAME_TITLE := 58.0  # what "Name" takes at the left of its field
## Left of the look pickers, and what goes in each column.
const LOOKS := {266: ["head", "hair_style", "beard"], 594: ["skin_tone", "hair_color", "body_type"]}
## The character is drawn at DETAIL times its size, for a finer line, and enlarged.
const DETAIL := 1.8
const ZOOM := 1.6 / DETAIL
const PORTRAIT := Rect2(378, 100, 204, 284)
const FEET := Vector2(566, 378)  # of the one of the world

var controller: CharacterCreateController
var _preview: CharacterPuppet
var _portrait: PortraitView
var _race_buttons := {}
var _class_buttons := {}
var _pickers := {}
var _sky: SplitSky
var _sheet: Control
var _race: Label
var _lore: Label
var _shown := [0, 0]  # race and class of the character on the island
var _name: LineEdit
var _status: Label


func _ready() -> void:
	controller = CharacterCreateController.new(Game.world)
	controller.log_event = Log.info
	_build()
	controller.changed.connect(_refresh)
	controller.status_changed.connect(func(key: String, is_error: bool) -> void: UiKit.show_status(_status, key, is_error))
	controller.created.connect(func(_guid: int) -> void:
		Audio.play("char_create")
		Game.change_screen(SELECT))
	_refresh()
	if await Game.take_shot("character_create"):
		Game.change_screen(SELECT)


func _refresh() -> void:
	_portrait.show_character(controller.race_id, controller.appearance)
	_preview.setup(controller.race_id, controller.appearance.merged({"class_id": controller.class_id}))
	for id in _race_buttons:
		_race_buttons[id].button_pressed = id == controller.race_id
	for id in _class_buttons:
		var b: BaseButton = _class_buttons[id]
		var reason := GameData.class_reason(controller.race_id, id)
		b.disabled = not GameData.is_allowed(controller.race_id, id)
		b.button_pressed = id == controller.class_id
		b.tooltip_text = reason if reason != "" else tr("CREATE_CLASS_NOT_ALLOWED").format({
			"race": GameData.race(controller.race_id)["name_plural"], "class": GameData.klass(id)["name"]})
	for slot in _pickers:
		_pickers[slot].show_option(int(controller.appearance[slot]), GameData.appearance_options(controller.race_id, slot))
	var race := GameData.race(controller.race_id)
	_sky.faction = int(race["faction"])
	_race.text = race["name_plural"]
	_lore.text = tr("CREATE_LORE_%s" % race["code"].to_upper())
	if _shown != [controller.race_id, controller.class_id]:
		_shown = [controller.race_id, controller.class_id]
		_hop()


## The new one lands.
func _hop() -> void:
	_preview.start_turn()
	_preview.scale = Vector2(ZOOM * 1.14, ZOOM * 0.84)
	create_tween().set_trans(Tween.TRANS_ELASTIC).set_ease(Tween.EASE_OUT) \
		.tween_property(_preview, "scale", Vector2(ZOOM, ZOOM), 0.7)


func _build() -> void:
	_sky = SplitSky.new()
	add_child(UiKit.full_rect(_sky))
	_sheet = Control.new()
	_sheet.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_sheet.size = SHEET
	add_child(_sheet)
	_center()
	resized.connect(_center)

	_portrait = PortraitView.new()
	_portrait.alive = true
	_portrait.position = PORTRAIT.position
	_portrait.size = PORTRAIT.size
	_sheet.add_child(_portrait)
	_preview = CharacterPuppet.new()
	_preview.spin = true
	_preview.size = DETAIL
	_preview.scale = Vector2(ZOOM, ZOOM)
	_preview.position = FEET
	_sheet.add_child(_preview)
	_add_races(GameData.FACTION_SEAL, "SealRaces", 42)
	_add_races(GameData.FACTION_VEIL, "VeilRaces", 710)
	_add_sign()
	_add_looks()
	_add_classes()

	_add_button(BigButton.new("COMMON_BACK", "tab_off", func() -> void: Game.change_screen(SELECT), "Back"), Rect2(30, 475, 92, 36), "font_sign")
	_add_button(BigButton.new("CREATE_RANDOM", "xp", func() -> void: controller.randomize_appearance(), "Random"), Rect2(184, 475, 112, 36), "font_sign")
	_add_name(Rect2(306, 473, 226, 38))
	_add_button(BigButton.new("CREATE_SUBMIT", "seal_wax", func() -> void: controller.create(_name.text), "Submit"), Rect2(542, 468, 234, 46), "font_title")
	_status = UiKit.inked(UiKit.label("", "Status"))
	_status.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	_status.position = Vector2(0, 517)
	_status.size = Vector2(SHEET.x, 18)
	_sheet.add_child(_status)


## In whole pixels, or the letters would be blurred.
func _center() -> void:
	_sheet.position = ((size - SHEET) / 2.0).round()


func _add_button(button: BigButton, rect: Rect2, font_size: String) -> void:
	button.add_theme_font_size_override("font_size", UiTheme.size(font_size))
	button.position = rect.position
	button.size = rect.size
	_sheet.add_child(button)


## The name of a side, what it wants and its races, from [param left].
func _add_races(faction: int, node_name: String, left: float) -> void:
	var side := Control.new()
	side.name = node_name
	side.mouse_filter = Control.MOUSE_FILTER_IGNORE
	side.position = Vector2(left, 0)
	_sheet.add_child(side)
	var of_seal := faction == GameData.FACTION_SEAL
	var title := UiKit.inked(UiKit.dynamic_label("Title"))
	title.text = GameData.faction_name(faction)
	UiTheme.style_title(title)
	title.add_theme_font_size_override("font_size", UiTheme.size("font_side"))
	title.position.y = 9
	var motto := UiKit.inked(UiKit.label("CREATE_MOTTO_SEAL" if of_seal else "CREATE_MOTTO_VEIL", "Motto"))
	motto.position.y = 54
	for line: Label in [title, motto]:
		line.size.x = RaceCard.SIZE.x * 2.0 + 12.0
		line.horizontal_alignment = HORIZONTAL_ALIGNMENT_LEFT if of_seal else HORIZONTAL_ALIGNMENT_RIGHT
		side.add_child(line)
	var races := GameData.races_of_faction(faction)
	for i in races.size():
		var id := int(races[i]["race_id"])
		var card := RaceCard.new(races[i], _choose_race.bind(id))
		card.position = Vector2(i % 2 * (RaceCard.SIZE.x + 12.0), 82 + i / 2 * (RaceCard.SIZE.y + 12.0))
		_race_buttons[id] = card
		side.add_child(card)


func _choose_race(id: int) -> void:
	if id != controller.race_id:
		Audio.play("faction_seal" if GameData.faction_of(id) == GameData.FACTION_SEAL else "faction_veil")
	controller.set_race(id)


## Who they are, on a piece of parchment.
func _add_sign() -> void:
	var sign_board := PanelContainer.new()
	sign_board.name = "Sign"
	sign_board.theme = UiTheme.paper()
	var style := UiTheme.paper_style()
	style.content_margin_top = 5
	style.content_margin_bottom = 7
	sign_board.add_theme_stylebox_override("panel", style)
	sign_board.position = Vector2(310, 14)
	sign_board.size = Vector2(340, 74)
	_sheet.add_child(sign_board)
	var lines := UiKit.vbox(0)
	sign_board.add_child(lines)
	_race = UiKit.dynamic_label("RaceName")
	UiTheme.style_title(_race)
	_race.add_theme_font_size_override("font_size", UiTheme.size("font_race"))
	UiKit.color_text(_race, UiTheme.color("paper_title"))
	_lore = UiKit.dynamic_label("Lore")
	_lore.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	for line: Label in [_race, _lore]:
		line.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
		lines.add_child(line)


func _add_looks() -> void:
	var looks := Control.new()
	looks.name = "Appearance"
	looks.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_sheet.add_child(looks)
	for left: int in LOOKS:
		for i in LOOKS[left].size():
			var picker := LookPicker.new(LOOKS[left][i], controller.step_appearance)
			picker.position = Vector2(left, 148 + i * 50)
			_pickers[picker.slot] = picker
			looks.add_child(picker)


func _add_classes() -> void:
	var bar := PanelContainer.new()
	bar.name = "ClassBar"
	bar.add_theme_stylebox_override("panel", BigButtonStyle.new(UiTheme.color("bar_panel"), UiTheme.color("ink")))
	bar.position = Vector2(180, 392)
	bar.size = Vector2(600, 72)
	_sheet.add_child(bar)
	var classes := UiKit.hbox(0)
	classes.name = "Classes"
	classes.alignment = BoxContainer.ALIGNMENT_CENTER
	bar.add_child(classes)
	for entry in GameData.classes():
		var id := int(entry["class_id"])
		var slot := ClassSlot.new(entry, controller.set_class.bind(id))
		_class_buttons[id] = slot
		classes.add_child(slot)


## The field to write, with what it is for at its left, inside the same box.
func _add_name(rect: Rect2) -> void:
	_name = LineEdit.new()
	_name.name = "Name"
	_name.theme = UiTheme.paper()
	_name.placeholder_text = "CREATE_NAME_HINT"
	_name.max_length = CharacterCreateController.NAME_MAX
	_name.add_theme_font_size_override("font_size", UiTheme.size("font_sign"))
	_name.position = rect.position + Vector2(NAME_TITLE, 0)
	_name.size = rect.size - Vector2(NAME_TITLE, 0)
	_name.text_submitted.connect(func(text: String) -> void: controller.create(text))
	_sheet.add_child(_name)
	var title := UiKit.label("CREATE_NAME", "NameTitle")
	title.add_theme_color_override("font_color", UiTheme.on_paper("text_dim"))
	title.vertical_alignment = VERTICAL_ALIGNMENT_CENTER
	title.position = rect.position + Vector2(12, 0)
	title.size.y = rect.size.y
	title.mouse_filter = Control.MOUSE_FILTER_STOP
	title.gui_input.connect(func(event: InputEvent) -> void:
		if event is InputEventMouseButton and event.pressed:
			_name.grab_focus())
	_sheet.add_child(title)
	for state in ["normal", "focus"]:
		var style := UiTheme.paper().get_stylebox(state, "LineEdit").duplicate() as StyleBoxFlat
		style.set_border_width_all(UiTheme.size("paper_border"))
		style.set_corner_radius_all(UiTheme.size("paper_radius"))
		style.content_margin_left = 4
		style.expand_margin_left = NAME_TITLE
		_name.add_theme_stylebox_override(state, style)
