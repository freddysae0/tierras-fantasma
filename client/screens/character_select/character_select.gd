extends Control
## Character selection (provisional, no art): list on the right, the chosen
## character in the middle, buttons below. Double click or Enter plays.

const CREATE := "res://screens/character_create/character_create.tscn"
const REALMS := "res://screens/realm_list/realm_list.tscn"
const WORLD := "res://screens/world/world_screen.tscn"
const MAX_CHARACTERS := 10
const LIST_TIMEOUT_SECONDS := 8.0

var controller: CharacterSelectController
var _list: VBoxContainer
var _preview: LpcCharacter
var _info: Label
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
	Game.world.disconnected.connect(_on_disconnected)
	# The server closes sessions idle for 15 minutes here (02, R4), among others.
	_closed.register(Opcodes.SMSG_SESSION_CLOSED, func(f: Dictionary) -> void:
		Game.logout_with_notice("SESSION_CLOSED_%s" % Opcodes.SessionCloseReason.find_key(f["reason"])))
	Game.world.packet_received.connect(_closed.dispatch)
	controller.refresh()
	_warn_if_slow()


func _unhandled_input(event: InputEvent) -> void:
	if event.is_action_pressed("ui_accept") and not _selected.is_empty():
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
		child.queue_free()
	_select({})
	var preselect := {}
	for c in characters:
		var b := UiKit.dynamic_button(_row_text(c), _select.bind(c))
		b.name = "Char%d" % c["guid"]
		b.alignment = HORIZONTAL_ALIGNMENT_LEFT
		b.toggle_mode = true
		b.gui_input.connect(func(e: InputEvent) -> void:
			if e is InputEventMouseButton and e.double_click:
				controller.enter(c))
		_list.add_child(b)
		if c["guid"] == last_guid or preselect.is_empty():
			preselect = c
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


func _row_text(c: Dictionary) -> String:
	var text := "%s   %s" % [c["name"], tr("CHAR_ROW").format({
		"level": c["level"], "race": GameData.race(c["race_id"]).get("name", "?"), "class": GameData.klass(c["class_id"]).get("name", "?")})]
	if c["purge_at"] > 0:
		text += "   (%s)" % tr("CHAR_ROW_DELETED")
	return text


func _select(c: Dictionary) -> void:
	_selected = c
	for b in _list.get_children():
		b.button_pressed = not c.is_empty() and b.name == "Char%d" % c["guid"]
	_preview.visible = not c.is_empty()
	_enter.disabled = c.is_empty() or not controller.playable(c)
	_delete.disabled = c.is_empty() or c["purge_at"] > 0
	if c.is_empty():
		_info.text = ""
		return
	_preview.setup(c["race_id"], c)
	var faction := GameData.faction_of(c["race_id"])
	_info.text = "%s\n%s\n%s" % [c["name"], _row_text(c).substr(c["name"].length()).strip_edges(), GameData.faction_name(faction)]
	_info.modulate = UiKit.FACTION_COLORS.get(faction, Color.WHITE)


func _on_entered_world(character: Dictionary, position: Dictionary) -> void:
	Game.start_world_backlog()
	Game.session["character"] = character
	Game.session["position"] = position
	Settings.set_value("realm", "last_character", character["name"])
	Settings.save()
	Game.change_screen(WORLD)


func _on_disconnected(reason: String) -> void:
	if reason != Transport.LOCAL_CLOSE:
		Game.logout_with_notice("LOGIN_DISCONNECTED")


func _ask_delete() -> void:
	if _selected.is_empty():
		return
	var dialog := ConfirmationDialog.new()
	dialog.name = "DeleteDialog"
	dialog.title = "CHAR_DELETE_TITLE"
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
	dialog.visibility_changed.connect(func() -> void: if not dialog.visible: dialog.queue_free())
	add_child(dialog)
	dialog.popup_centered(Vector2i(360, 140))
	input.grab_focus()


func _build() -> void:
	var root := UiKit.full_rect(MarginContainer.new())
	for side in ["left", "right", "top", "bottom"]:
		root.add_theme_constant_override("margin_" + side, 16)
	add_child(root)
	var columns := UiKit.hbox(16)
	root.add_child(columns)

	var middle := UiKit.vbox(8)
	middle.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	columns.add_child(middle)
	var stage := Control.new()
	stage.custom_minimum_size = Vector2(0, 260)
	stage.size_flags_vertical = Control.SIZE_EXPAND_FILL
	middle.add_child(stage)
	_preview = LpcCharacter.new()
	_preview.spin = true
	_preview.scale = Vector2(4, 4)
	stage.resized.connect(func() -> void: _preview.position = Vector2(stage.size.x / 2, stage.size.y * 0.85))
	stage.add_child(_preview)
	_info = UiKit.dynamic_label("Info")
	_info.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	middle.add_child(_info)
	_status = UiKit.label("", "Status")
	_status.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	middle.add_child(_status)
	var buttons := UiKit.hbox()
	buttons.alignment = BoxContainer.ALIGNMENT_CENTER
	_enter = UiKit.button("CHAR_ENTER_WORLD", func() -> void: controller.enter(_selected), "Enter")
	buttons.add_child(_enter)
	middle.add_child(buttons)

	var right := UiKit.vbox(6)
	right.custom_minimum_size = Vector2(300, 0)
	columns.add_child(right)
	right.add_child(UiKit.label("CHAR_SELECT_TITLE", "Title"))
	_list = UiKit.vbox(4)
	_list.name = "Characters"
	_list.size_flags_vertical = Control.SIZE_EXPAND_FILL
	right.add_child(_list)
	_create = UiKit.button("CHAR_CREATE", func() -> void: Game.change_screen(CREATE), "Create")
	right.add_child(_create)
	_delete = UiKit.button("CHAR_DELETE", _ask_delete, "Delete")
	right.add_child(_delete)
	right.add_child(UiKit.button("CHAR_CHANGE_REALM", _change_realm, "ChangeRealm"))
	right.add_child(UiKit.button("COMMON_BACK", Game.logout_to_login, "Back"))


func _change_realm() -> void:
	# Back to the realm list needs a fresh authserver login: as in WoW, the
	# client goes back to the login screen keeping the account name.
	Settings.set_value("realm", "last_id", 0)
	Game.logout_to_login()
