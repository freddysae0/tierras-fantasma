extends Control
## Provisional login screen (no art yet): account, password, "remember
## account", Enter and Quit. The logic lives in LoginController; this script
## only builds the nodes and shows what the controller reports.
## Texts are keys of i18n/es.json, translated automatically by Godot.

var controller: LoginController

var _account: LineEdit
var _password: LineEdit
var _remember: CheckBox
var _submit: Button
var _status: Label


func _ready() -> void:
	_build()
	controller = LoginController.new(Game.open_auth(), Game.args.server_host, Game.args.server_port)
	controller.log_event = Log.info
	controller.status_changed.connect(_on_status_changed)
	controller.logged_in.connect(_on_logged_in)
	_remember.button_pressed = Settings.get_value("account", "remember")
	_account.text = Settings.get_value("account", "name") if _remember.button_pressed else ""
	(_password if not _account.text.is_empty() else _account).grab_focus()
	if not Game.args.autologin_account.is_empty():
		_account.text = Game.args.autologin_account
		_password.text = Game.args.autologin_password
		_on_submit()
	elif await Game.take_shot("login"):
		# Second capture: the same screen with the F3 panel, once it has refreshed.
		Game.debug_overlay.visible = true
		await get_tree().create_timer(2.0).timeout
		await Game.take_shot("login_f3")
		Game.debug_overlay.visible = false
		if Game.args.use_mock:
			# Walk on through the screens with the simulated test account.
			_account.text = "prueba"
			controller.submit("prueba", "prueba")
		else:
			Game.quit(0, "shots_done")


func _on_submit() -> void:
	var password := _password.text
	_password.text = ""  # the field never keeps the password after sending
	controller.submit(_account.text, password)


func _on_status_changed(text_key: String, is_error: bool) -> void:
	_status.text = text_key
	_status.modulate = Color(1.0, 0.45, 0.4) if is_error else Color.WHITE
	_submit.disabled = controller.step == LoginController.Step.CONNECTING \
		or controller.step == LoginController.Step.WAITING


func _on_logged_in() -> void:
	Settings.set_value("account", "remember", _remember.button_pressed)
	Settings.set_value("account", "name", _account.text.strip_edges() if _remember.button_pressed else "")
	Settings.save()
	Game.session = {"account": _account.text.strip_edges()}
	Game.change_screen("res://screens/realm_list/realm_list.tscn")


func _build() -> void:
	set_anchors_preset(Control.PRESET_FULL_RECT)
	var center := CenterContainer.new()
	center.set_anchors_preset(Control.PRESET_FULL_RECT)
	add_child(center)
	var box := VBoxContainer.new()
	box.custom_minimum_size = Vector2(260, 0)
	box.add_theme_constant_override("separation", 8)
	center.add_child(box)

	var title := Label.new()
	title.name = "Title"
	title.text = "GAME_TITLE"
	title.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	box.add_child(title)

	_account = LineEdit.new()
	_account.name = "Account"
	_account.placeholder_text = "LOGIN_ACCOUNT"
	_account.max_length = 32
	box.add_child(_account)

	_password = LineEdit.new()
	_password.name = "Password"
	_password.placeholder_text = "LOGIN_PASSWORD"
	_password.secret = true
	_password.max_length = 128
	_password.text_submitted.connect(func(_text: String) -> void: _on_submit())
	box.add_child(_password)
	_account.text_submitted.connect(func(_text: String) -> void: _password.grab_focus())

	_remember = CheckBox.new()
	_remember.name = "Remember"
	_remember.text = "LOGIN_REMEMBER"
	box.add_child(_remember)

	_submit = Button.new()
	_submit.name = "Submit"
	_submit.text = "LOGIN_SUBMIT"
	_submit.pressed.connect(_on_submit)
	box.add_child(_submit)

	var quit := Button.new()
	quit.name = "Quit"
	quit.text = "LOGIN_QUIT"
	quit.pressed.connect(func() -> void: Game.quit(0, "login_quit"))
	box.add_child(quit)

	_status = Label.new()
	_status.name = "Status"
	_status.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	_status.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	box.add_child(_status)

	if Game.args.use_mock:
		var notice := Label.new()
		notice.name = "MockNotice"
		notice.text = "LOGIN_MOCK_NOTICE"
		notice.modulate = Color(1.0, 0.85, 0.3)
		notice.set_anchors_preset(Control.PRESET_BOTTOM_LEFT)
		notice.position = Vector2(8, -24)
		add_child(notice)
