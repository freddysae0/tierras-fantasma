extends Control
## Character selection: list on the right, the portrait of the chosen character
## under the sky of its side, with how it is seen in the world; buttons below. Double click or Enter plays.

const CREATE := "res://screens/character_create/character_create.tscn"
const REALMS := "res://screens/realm_list/realm_list.tscn"
const WORLD := "res://screens/world/world_screen.tscn"
const MAX_CHARACTERS := 10
const LIST_TIMEOUT_SECONDS := 8.0
const PORTRAIT := Rect2(176, 92, 292, 362)
const FEET := Vector2(452, 440)  # of the one of the world
## How far each side pushes the tear: the sky of the character fills its place.
const PUSHES := {GameData.FACTION_SEAL: 150.0, GameData.FACTION_VEIL: -455.0}
## The character is drawn at DETAIL times its size, for a finer line, and enlarged.
const DETAIL := 1.8
const ZOOM := 1.9 / DETAIL

var controller: CharacterSelectController
var _list: VBoxContainer
var _preview: CharacterPuppet
var _sky: SplitSky
var _portrait: PortraitView
var _sign: Control
var _name: Label
var _info: Label
var _nobody: Label
var _status: Label
var _enter: Button
var _delete: Button
var _create: Button
var _selected := {}
var _list_arrived := false
var _autocreated := false
var _closed := PacketDispatcher.new()


func _ready() -> void:
	_build()
	controller = CharacterSelectController.new(Game.world)
	controller.log_event = Log.info
	controller.characters_received.connect(_on_characters)
	controller.status_changed.connect(func(key: String, is_error: bool) -> void: UiKit.show_status(_status, key, is_error))
	controller.entered_world.connect(_on_entered_world)
	controller.first_login_intro.connect(func(race: int, text: int) -> void: Game.session["intro"] = {"race_id": race, "text_id": text})
	# The server closes sessions idle for 15 minutes here (02, R4), among others.
	_closed.register(Opcodes.SMSG_SESSION_CLOSED, func(f: Dictionary) -> void:
		Game.logout_with_notice("SESSION_CLOSED_%s" % Opcodes.SessionCloseReason.find_key(f["reason"])))
	Game.world.packet_received.connect(_closed.dispatch)
	controller.refresh()
	_warn_if_slow()


func _unhandled_input(event: InputEvent) -> void:
	if UiKit.is_enter(event) and not _selected.is_empty():
		controller.enter(_selected)


## If the list does not arrive in a few seconds, say so instead of showing an
## empty screen (the server may not have the characters system yet).
func _warn_if_slow() -> void:
	UiKit.show_status(_status, "CHAR_LOADING", false)
	await get_tree().create_timer(LIST_TIMEOUT_SECONDS).timeout
	if is_inside_tree() and not _list_arrived:
		UiKit.show_status(_status, "CHAR_LIST_TIMEOUT", true)
		Log.warn("character.list_timeout", {"seconds": LIST_TIMEOUT_SECONDS})


func _on_characters(characters: Array, last_guid: int) -> void:
	_list_arrived = true
	UiKit.show_status(_status, "", false)
	for child in _list.get_children():
		_list.remove_child(child)  # or the new ones would not get their names
		child.queue_free()
	_select({})
	var preselect := {}
	for c in characters:
		var b := CharacterCard.new(c, _pick.bind(c))
		b.gui_input.connect(func(e: InputEvent) -> void:
			if e is InputEventMouseButton and e.double_click:
				controller.enter(c))
		_list.add_child(b)
		if c["guid"] == last_guid or preselect.is_empty():
			preselect = c
	_nobody.visible = characters.is_empty()
	_create.disabled = characters.filter(controller.playable).size() >= MAX_CHARACTERS
	if not preselect.is_empty():
		_select(preselect)
	if not Game.args.autochar.is_empty():
		for c in characters:
			if c["name"].to_lower() == Game.args.autochar.to_lower():
				controller.enter(c)
				return
		if not Game.args.autocreate.is_empty() and not _autocreated:
			_autocreated = true
			_auto_create(Game.args.autocreate)
			return
	if await Game.take_shot("character_select"):
		Game.change_screen(CREATE)
	elif not Game.args.shots_directory.is_empty() and not preselect.is_empty():
		controller.enter(preselect)  # shots: the selection was already captured


## Test mode (--autocreate): create the character without the creation screen.
func _auto_create(spec: Dictionary) -> void:
	var creator := CharacterCreateController.new(Game.world)
	creator.log_event = Log.info
	creator.set_race(spec["race_id"])
	creator.set_class(spec["class_id"])
	creator.status_changed.connect(func(key: String, is_error: bool) -> void: UiKit.show_status(_status, key, is_error))
	creator.created.connect(func(_guid: int) -> void:
		remove_meta("auto_creator")  # done: stop listening to the connection
		controller.refresh())
	creator.create(spec["name"])
	set_meta("auto_creator", creator)  # keep it alive until the answer arrives


func _pick(c: Dictionary) -> void:
	if c != _selected:
		Audio.play("char_select")
	_select(c)


func _select(c: Dictionary) -> void:
	_selected = c
	for b in _list.get_children():
		b.button_pressed = not c.is_empty() and b.name == "Char%d" % c["guid"]
	_preview.visible = not c.is_empty()
	_portrait.visible = not c.is_empty()
	_sign.visible = not c.is_empty()
	_enter.disabled = c.is_empty() or not controller.playable(c)
	_delete.disabled = c.is_empty() or c["purge_at"] > 0
	if c.is_empty():
		return
	_portrait.gone = c["purge_at"] > 0
	_portrait.show_character(int(c["race_id"]), c)
	_preview.setup(c["race_id"], c)
	_preview.start_turn()
	_preview.modulate = Color(1, 1, 1, 0.45 if c["purge_at"] > 0 else 1.0)  # a ghost
	var faction := GameData.faction_of(c["race_id"])
	_sky.faction = faction
	_name.text = c["name"]
	_info.text = "%s · %s" % [tr("CHAR_ROW").format({"level": c["level"], "race": GameData.race(c["race_id"]).get("name", "?"),
		"class": GameData.klass(c["class_id"]).get("name", "?")}), GameData.faction_name(faction)]
	_preview.scale = Vector2(ZOOM * 1.14, ZOOM * 0.84)  # it lands
	create_tween().set_trans(Tween.TRANS_ELASTIC).set_ease(Tween.EASE_OUT) \
		.tween_property(_preview, "scale", Vector2(ZOOM, ZOOM), 0.7)


func _on_entered_world(character: Dictionary, position: Dictionary) -> void:
	Audio.play("enter_world")
	Game.start_world_backlog()
	Game.session["character"] = character
	Game.session["position"] = position
	Settings.set_value("realm", "last_character", character["name"])
	Settings.save()
	Game.change_screen(WORLD)


func _ask_delete() -> void:
	if _selected.is_empty():
		return
	var dialog := UiKit.question("CHAR_DELETE_TITLE", "", "CHAR_DELETE")
	dialog.name = "DeleteDialog"
	var box := UiKit.vbox()
	var text := UiKit.dynamic_label()
	text.text = tr("CHAR_DELETE_PROMPT").format({"name": _selected["name"]})
	box.add_child(text)
	var input := LineEdit.new()
	input.placeholder_text = "BORRAR"
	box.add_child(input)
	dialog.add_child(box)
	var target := _selected
	dialog.confirmed.connect(func() -> void: controller.delete(target, input.text))
	add_child(dialog)
	dialog.popup_centered(Vector2i(360, 140))
	input.grab_focus()


func _build() -> void:
	_sky = SplitSky.new()
	_sky.pushes = PUSHES
	add_child(UiKit.full_rect(_sky))
	var sheet := MenuSheet.new()
	add_child(sheet)
	_portrait = PortraitView.new()
	_portrait.alive = true
	_portrait.visible = false
	sheet.put(_portrait, PORTRAIT)
	_preview = CharacterPuppet.new()
	_preview.spin = true
	_preview.size = DETAIL
	_preview.scale = Vector2(ZOOM, ZOOM)
	_preview.position = FEET
	_preview.visible = false
	sheet.add_child(_preview)
	_add_sign(sheet)
	_enter = sheet.put_button(BigButton.new("CHAR_ENTER_WORLD", "seal_wax", func() -> void: controller.enter(_selected), "Enter"),
		Rect2(205, 466, 234, 46), "font_title")
	_enter.disabled = true  # until there is a character to enter with
	sheet.put_button(BigButton.new("COMMON_BACK", "tab_off", Game.logout_to_login, "Back"), Rect2(30, 475, 92, 36))
	_add_list(sheet)
	_status = sheet.put_status()


## Who the one of the portrait is, on a piece of parchment.
func _add_sign(sheet: MenuSheet) -> void:
	var board := PanelContainer.new()
	board.name = "Sign"
	board.theme = UiTheme.paper()
	var style := UiTheme.paper_style()
	style.content_margin_top = 5
	style.content_margin_bottom = 7
	board.add_theme_stylebox_override("panel", style)
	_sign = sheet.put(board, Rect2(PORTRAIT.get_center().x - 160.0, 18, 320, 60))
	_sign.visible = false
	var lines := UiKit.vbox(0)
	board.add_child(lines)
	_name = UiKit.dynamic_label("CharacterName")
	UiTheme.style_title(_name)
	_name.add_theme_font_size_override("font_size", UiTheme.size("font_race"))
	UiKit.color_text(_name, UiTheme.color("paper_title"))
	_info = UiKit.dynamic_label("Info")
	for line: Label in [_name, _info]:
		line.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
		lines.add_child(line)


func _add_list(sheet: MenuSheet) -> void:
	sheet.put_title("CHAR_SELECT_TITLE", Rect2(644, 12, CharacterCard.SIZE.x, 46))
	var scroll := ScrollContainer.new()
	scroll.horizontal_scroll_mode = ScrollContainer.SCROLL_MODE_DISABLED
	sheet.put(scroll, Rect2(644, 64, CharacterCard.SIZE.x + 14.0, 354))
	_list = UiKit.vbox(4)
	_list.name = "Characters"
	scroll.add_child(_list)
	_nobody = UiKit.inked(UiKit.dynamic_label("Nobody"))
	_nobody.text = "%s\n%s" % [tr("CHAR_NOBODY"), tr("CHAR_NOBODY_HINT")]
	_nobody.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	_nobody.vertical_alignment = VERTICAL_ALIGNMENT_CENTER
	_nobody.visible = false
	sheet.put(_nobody, Rect2(644, 200, CharacterCard.SIZE.x, 50))
	_create = sheet.put_button(BigButton.new("CHAR_CREATE", "xp", func() -> void: Game.change_screen(CREATE), "Create"), Rect2(644, 428, 280, 40))
	sheet.put_button(BigButton.new("CHAR_CHANGE_REALM", "tab_off", _change_realm, "ChangeRealm"), Rect2(644, 475, 137, 36), "font")
	_delete = sheet.put_button(BigButton.new("CHAR_DELETE", "tab_off", _ask_delete, "Delete"), Rect2(787, 475, 137, 36), "font")


func _change_realm() -> void:
	# Back to the realm list needs a fresh authserver login: as in WoW, the
	# client goes back to the login screen keeping the account name.
	Settings.set_value("realm", "last_id", 0)
	Game.logout_to_login()
