extends Control
## Provisional login screen (no art yet): account, password, "remember
## account", Enter and Quit. The logic lives in LoginController; this script
## only builds the nodes and shows what the controller reports.
## Texts are keys of i18n/es.json, translated automatically by Godot.

## Shown until GET /v1/terms answers (Auth.MinimumAge, AGENTS.md decision 16).
const DEFAULT_MINIMUM_AGE := 14

var controller: LoginController

var _account: LineEdit
var _password: LineEdit
var _remember: CheckBox
var _submit: Button
var _status: Label
var _repeat: LineEdit
var _accept_terms: CheckBox
var _read_terms: Button
var _mode_button: Button
var _registering := false


func _ready() -> void:
	_build()
	controller = LoginController.new(Game.auth_api())
	controller.log_event = Log.info
	controller.registered.connect(func() -> void: _set_registering(false))
	controller.terms_loaded.connect(_show_minimum_age)
	controller.status_changed.connect(_on_status_changed)
	controller.logged_in.connect(_on_logged_in)
	_remember.button_pressed = Settings.get_value("account", "remember")
	_account.text = Settings.get_value("account", "name") if _remember.button_pressed else ""
	(_password if not _account.text.is_empty() else _account).grab_focus()
	var notice: String = Game.session.get("notice", "")
	if notice != "":
		UiKit.show_status(_status, notice, true)
		Game.session.erase("notice")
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
	var repeated := _repeat.text
	_password.text = ""  # the fields never keep the password after sending
	_repeat.text = ""
	if _registering:
		controller.register(_account.text, password, repeated, _accept_terms.button_pressed)
	else:
		controller.submit(_account.text, password)


## Switches between "log in" and "create account" (same fields plus the
## repeated password and the age and terms box, R4).
func _set_registering(on: bool) -> void:
	_registering = on
	_repeat.visible = on
	_accept_terms.visible = on
	_accept_terms.button_pressed = false
	_read_terms.visible = on
	_remember.visible = not on
	if on and controller.terms.is_empty():
		controller.load_terms()  # fills in the real minimum age when it answers
	_submit.text = "REGISTER_SUBMIT" if on else "LOGIN_SUBMIT"
	_mode_button.text = "REGISTER_BACK" if on else "REGISTER_OPEN"


func _on_status_changed(text_key: String, is_error: bool) -> void:
	_status.text = text_key
	_status.modulate = Color(1.0, 0.45, 0.4) if is_error else Color.WHITE
	_submit.disabled = controller.step == LoginController.Step.WAITING


func _on_logged_in() -> void:
	Audio.play("login_ok")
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
	UiTheme.style_title(title)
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

	_repeat = LineEdit.new()
	_repeat.name = "Repeat"
	_repeat.placeholder_text = "REGISTER_REPEAT"
	_repeat.secret = true
	_repeat.max_length = 128
	_repeat.visible = false
	_repeat.text_submitted.connect(func(_text: String) -> void: _on_submit())
	box.add_child(_repeat)

	_accept_terms = CheckBox.new()
	_accept_terms.name = "AcceptTerms"
	_accept_terms.auto_translate_mode = Node.AUTO_TRANSLATE_MODE_DISABLED  # text built with the age
	_accept_terms.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	_accept_terms.custom_minimum_size = Vector2(260, 0)
	_accept_terms.visible = false
	box.add_child(_accept_terms)
	_show_minimum_age(DEFAULT_MINIMUM_AGE)

	_read_terms = UiKit.button("TERMS_OPEN", _show_terms, "ReadTerms")
	_read_terms.visible = false
	box.add_child(_read_terms)

	_remember = CheckBox.new()
	_remember.name = "Remember"
	_remember.text = "LOGIN_REMEMBER"
	box.add_child(_remember)

	_submit = Button.new()
	_submit.name = "Submit"
	_submit.text = "LOGIN_SUBMIT"
	_submit.pressed.connect(_on_submit)
	box.add_child(_submit)

	_mode_button = UiKit.button("REGISTER_OPEN", func() -> void: _set_registering(not _registering), "Register")
	box.add_child(_mode_button)

	box.add_child(UiKit.button("CREDITS_OPEN", _show_credits, "Credits"))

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


func _show_minimum_age(minimum_age: int) -> void:
	_accept_terms.text = tr("REGISTER_ACCEPT_TERMS").format({"age": minimum_age})


## The rules and the privacy policy the box refers to.
func _show_terms() -> void:
	var window := AcceptDialog.new()
	window.title = "TERMS_TITLE"
	window.ok_button_text = "COMMON_CLOSE"
	var text := RichTextLabel.new()
	text.custom_minimum_size = Vector2(560, 360)
	text.text = "TERMS_TEXT"
	window.add_child(text)
	window.visibility_changed.connect(func() -> void: if not window.visible: window.queue_free())
	add_child(window)
	window.popup_centered()


## Authors of every LPC piece (their licences require showing them).
func _show_credits() -> void:
	var window := AcceptDialog.new()
	window.title = "CREDITS_TITLE"
	window.ok_button_text = "COMMON_CLOSE"
	var text := RichTextLabel.new()
	text.auto_translate_mode = Node.AUTO_TRANSLATE_MODE_DISABLED
	text.custom_minimum_size = Vector2(560, 360)
	text.text = Credits.read()
	window.add_child(text)
	window.visibility_changed.connect(func() -> void: if not window.visible: window.queue_free())
	add_child(window)
	window.popup_centered()
