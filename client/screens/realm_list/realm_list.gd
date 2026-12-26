extends Control
## Realm list: each realm is a card with its harbour, over the one of the login
## screen. As in WoW, if the last realm used is online, it is entered directly.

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
		_list.remove_child(child)  # or the new ones would not get their names
		child.queue_free()
	var last_id: int = Settings.get_value("realm", "last_id")
	for realm in realms:
		_list.add_child(RealmCard.new(realm, controller.choose.bind(realm)))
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


func _on_entered_realm(realm: Dictionary) -> void:
	Settings.set_value("realm", "last_id", int(realm["id"]))
	Settings.save()
	Game.session["realm"] = realm
	Game.session["access_level"] = controller.access_level
	Game.change_screen(CHARACTER_SELECT)


func _build() -> void:
	var harbour := Harbour.new()
	harbour.dimmed = 0.45
	add_child(UiKit.full_rect(harbour))
	var sheet := MenuSheet.new()
	add_child(sheet)
	sheet.put_title("REALM_TITLE", Rect2(180, 24, 600, 46), "font_side")
	var scroll := ScrollContainer.new()
	scroll.horizontal_scroll_mode = ScrollContainer.SCROLL_MODE_DISABLED
	sheet.put(scroll, Rect2(180, 88, RealmCard.SIZE.x + 14.0, 372))
	_list = UiKit.vbox(10)
	_list.name = "Realms"
	scroll.add_child(_list)
	sheet.put_button(BigButton.new("COMMON_BACK", "tab_off", Game.logout_to_login, "Back"), Rect2(30, 475, 92, 36))
	sheet.put_button(BigButton.new("REALM_REFRESH", "xp", func() -> void: controller.refresh(), "Refresh"), Rect2(418, 475, 124, 36))
	_status = sheet.put_status()
