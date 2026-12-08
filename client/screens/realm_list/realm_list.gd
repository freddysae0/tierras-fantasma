extends Control
## Realm list (provisional, no art). As in WoW, if the last realm used is
## online, it is entered directly.

const CHARACTER_SELECT := "res://screens/character_select/character_select.tscn"

var controller: RealmListController
var _list: VBoxContainer
var _status: Label
var _auto_enter := true


func _ready() -> void:
	_build()
	controller = RealmListController.new(Game.auth_api(), Game.open_world)
	controller.log_event = Log.info
	controller.realms_received.connect(_on_realms)
	controller.status_changed.connect(func(key: String, is_error: bool) -> void: UiKit.show_status(_status, key, is_error))
	controller.entered_realm.connect(_on_entered_realm)
	controller.session_expired.connect(Game.logout_to_login)
	controller.refresh()


func _on_realms(realms: Array) -> void:
	for child in _list.get_children():
		child.queue_free()
	var last_id: int = Settings.get_value("realm", "last_id")
	for realm in realms:
		var row := UiKit.dynamic_button(_describe(realm), controller.choose.bind(realm))
		row.name = "Realm%d" % realm["id"]
		row.alignment = HORIZONTAL_ALIGNMENT_LEFT
		row.disabled = realm["status"] == Opcodes.RealmStatus.REALM_OFFLINE
		_list.add_child(row)
	if _auto_enter and Game.args.shots_directory.is_empty():
		_auto_enter = false
		for realm in realms:
			var online: bool = realm["status"] != Opcodes.RealmStatus.REALM_OFFLINE
			# The last realm used, or (with --autologin) the first one online.
			if online and (realm["id"] == last_id or not Game.args.autologin_account.is_empty()):
				controller.choose(realm)
				return
	if await Game.take_shot("realm_list"):
		controller.choose(realms[0])


func _describe(realm: Dictionary) -> String:
	return "%s   ·   %s   ·   %s   ·   %s" % [
		realm["name"],
		tr("REALM_STATUS_%s" % Opcodes.RealmStatus.find_key(realm["status"])),
		tr("REALM_%s" % Opcodes.RealmPopulation.find_key(realm["population"])),
		tr("REALM_CHARACTERS").format({"n": realm["characters"]}),
	]


func _on_entered_realm(realm: Dictionary) -> void:
	Settings.set_value("realm", "last_id", int(realm["id"]))
	Settings.save()
	Game.session["realm"] = realm
	Game.change_screen(CHARACTER_SELECT)


func _build() -> void:
	var center := UiKit.full_rect(CenterContainer.new())
	add_child(center)
	var box := UiKit.vbox(8)
	box.custom_minimum_size = Vector2(520, 0)
	center.add_child(box)
	box.add_child(UiKit.label("REALM_TITLE", "Title"))
	_list = UiKit.vbox(4)
	_list.name = "Realms"
	box.add_child(_list)
	var buttons := UiKit.hbox()
	buttons.add_child(UiKit.button("REALM_REFRESH", func() -> void: controller.refresh(), "Refresh"))
	buttons.add_child(UiKit.button("COMMON_BACK", Game.logout_to_login, "Back"))
	box.add_child(buttons)
	_status = UiKit.label("", "Status")
	_status.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	box.add_child(_status)
