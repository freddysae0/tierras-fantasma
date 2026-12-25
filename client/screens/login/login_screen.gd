extends Control
## Login screen: a card with account, password and "remember account", over
## the sea of the ghost islands. The island in front is a whale that shuts its
## eyes while a password is written. The logic lives in LoginController; this
## script only builds the nodes and shows what the controller reports.
## Texts are keys of i18n/es.json, translated automatically by Godot.

## Shown until GET /v1/terms answers (Auth.MinimumAge, AGENTS.md decision 16).
const DEFAULT_MINIMUM_AGE := 14
const CARD_WIDTH := 262.0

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
var _card_title: Label
var _whale: WhaleIsland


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
		_status.show()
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
	_card_title.text = "REGISTER_TITLE" if on else "LOGIN_TITLE"
	_mode_button.text = "REGISTER_BACK" if on else "REGISTER_OPEN"


func _change_mode() -> void:
	_status.hide()  # what it said was about the other form
	_set_registering(not _registering)


func _on_status_changed(text_key: String, is_error: bool) -> void:
	UiKit.show_status(_status, text_key, is_error)
	_status.visible = text_key != ""
	if is_error:
		_whale.dive()
	_submit.disabled = controller.step == LoginController.Step.WAITING


func _on_logged_in() -> void:
	Settings.set_value("account", "remember", _remember.button_pressed)
	Settings.set_value("account", "name", _account.text.strip_edges() if _remember.button_pressed else "")
	Settings.save()
	Game.session = {"account": _account.text.strip_edges()}
	Game.change_screen("res://screens/realm_list/realm_list.tscn")


## It looks at the mouse, but never at a password.
func _process(_delta: float) -> void:
	_whale.look_at_point = get_global_mouse_position()
	_whale.asleep = [_password, _repeat].any(func(field: LineEdit) -> bool: return field.has_focus() and field.text != "")


func _build() -> void:
	var sea := GhostSea.new()
	add_child(UiKit.full_rect(sea))
	_whale = WhaleIsland.new()
	_whale.scale = Vector2(1.45, 1.45)
	sea.add_afloat(_whale, Vector2(338, 386))
	var sheet := MenuSheet.new()
	add_child(sheet)
	sheet.put_title("GAME_TITLE", Rect2(24, 44, 580, 90), "font_logo")
	var subtitle := UiKit.inked(UiKit.label("LOGIN_MOTTO", "Motto"))
	subtitle.add_theme_font_size_override("font_size", UiTheme.size("font_sign"))
	subtitle.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	sheet.put(subtitle, Rect2(24, 134, 580, 22))
	sheet.put(_build_card(), Rect2(620, 0, 320, MenuSheet.SIZE.y))
	sheet.put_button(BigButton.new("LOGIN_QUIT", "tab_off", func() -> void: Game.quit(0, "login_quit"), "Quit"), Rect2(30, 475, 92, 36))
	sheet.put_button(BigButton.new("CREDITS_OPEN", "tab_off", _show_credits, "Credits"), Rect2(132, 475, 112, 36))
	if Game.args.use_mock:
		var notice := UiKit.inked(UiKit.label("LOGIN_MOCK_NOTICE", "MockNotice"))
		UiKit.color_text(notice, UiTheme.color("gold"))
		sheet.put(notice, Rect2(256, 484, 160, 18))


## The parchment with what has to be filled in, in the middle of its place
## whatever its height: creating an account needs more fields.
func _build_card() -> Control:
	var place := CenterContainer.new()
	place.mouse_filter = Control.MOUSE_FILTER_IGNORE
	var card := PanelContainer.new()
	card.name = "Card"
	card.theme = UiTheme.paper()
	var style := UiTheme.paper_style()
	style.set_content_margin_all(18)
	card.add_theme_stylebox_override("panel", style)
	place.add_child(card)
	var box := UiKit.vbox(9)
	box.custom_minimum_size.x = CARD_WIDTH
	card.add_child(box)

	_card_title = UiKit.label("LOGIN_TITLE", "CardTitle")
	UiTheme.style_title(_card_title)
	_card_title.add_theme_font_size_override("font_size", UiTheme.size("font_race"))
	UiKit.color_text(_card_title, UiTheme.color("paper_title"))
	_card_title.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	box.add_child(_card_title)

	_account = _field("Account", "LOGIN_ACCOUNT", 32)
	box.add_child(_account)
	_password = _field("Password", "LOGIN_PASSWORD", 128, true)
	box.add_child(_password)
	_account.text_submitted.connect(func(_text: String) -> void: _password.grab_focus())
	_repeat = _field("Repeat", "REGISTER_REPEAT", 128, true)
	_repeat.visible = false
	box.add_child(_repeat)
	for field: LineEdit in [_password, _repeat]:
		field.text_submitted.connect(func(_text: String) -> void: _on_submit())

	_accept_terms = CheckBox.new()
	_accept_terms.name = "AcceptTerms"
	_accept_terms.auto_translate_mode = Node.AUTO_TRANSLATE_MODE_DISABLED  # text built with the age
	_accept_terms.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	_accept_terms.custom_minimum_size = Vector2(CARD_WIDTH, 0)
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

	_submit = BigButton.new("LOGIN_SUBMIT", "seal_wax", _on_submit, "Submit")
	_submit.custom_minimum_size.y = 46
	box.add_child(_submit)
	_status = UiKit.label("", "Status")
	_status.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	_status.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	_status.custom_minimum_size.x = CARD_WIDTH
	_status.visible = false
	box.add_child(_status)
	_mode_button = UiKit.button("REGISTER_OPEN", _change_mode, "Register")
	box.add_child(_mode_button)
	return place


func _field(node_name: String, hint_key: String, longest: int, secret := false) -> LineEdit:
	var field := LineEdit.new()
	field.name = node_name
	field.placeholder_text = hint_key
	field.max_length = longest
	field.secret = secret
	field.custom_minimum_size.y = 34
	field.add_theme_font_size_override("font_size", UiTheme.size("font_sign"))
	return field


func _show_minimum_age(minimum_age: int) -> void:
	_accept_terms.text = tr("REGISTER_ACCEPT_TERMS").format({"age": minimum_age})


## The rules and the privacy policy the box refers to.
func _show_terms() -> void:
	var window := UiKit.reading("TERMS_TITLE")
	window.get_node("Text").text = "TERMS_TEXT"
	add_child(window)
	window.popup_centered()


## Authors of every LPC piece (their licences require showing them).
func _show_credits() -> void:
	var window := UiKit.reading("CREDITS_TITLE")
	var text: RichTextLabel = window.get_node("Text")
	text.auto_translate_mode = Node.AUTO_TRANSLATE_MODE_DISABLED
	text.text = Credits.read()
	add_child(window)
	window.popup_centered()
