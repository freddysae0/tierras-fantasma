class_name ChatFrame
extends PanelContainer
## Chat window at the bottom left: tabs General / Facción / Sistema, the
## lines coloured by type, and a line edit that opens with Enter.
## Clicking a name offers to whisper or report that message.

const COLOR_TOKENS := {
	Opcodes.ChatMsgType.CHAT_MSG_SAY: "chat_say", Opcodes.ChatMsgType.CHAT_MSG_YELL: "chat_yell",
	Opcodes.ChatMsgType.CHAT_MSG_EMOTE: "chat_emote", Opcodes.ChatMsgType.CHAT_MSG_WHISPER: "chat_whisper",
	Opcodes.ChatMsgType.CHAT_MSG_WHISPER_INFORM: "chat_whisper", Opcodes.ChatMsgType.CHAT_MSG_CHANNEL: "chat_channel",
	Opcodes.ChatMsgType.CHAT_MSG_FACTION: "chat_faction", Opcodes.ChatMsgType.CHAT_MSG_PARTY: "chat_party",
	Opcodes.ChatMsgType.CHAT_MSG_GUILD: "chat_guild", ChatController.SYSTEM: "chat_system",
}
const TABS: Array[String] = ["general", "faction", "system"]
const MAX_LINES := 200

var controller: ChatController
var input := LineEdit.new()
var _tab_bar := TabBar.new()
var _log := RichTextLabel.new()
var _log_area := Control.new()  # the room for _log, which takes whole lines of it
var _lines := {"general": [], "faction": [], "system": []}
var _menu := PopupMenu.new()
var _menu_line := {}


func setup(chat: ChatController) -> void:
	controller = chat
	controller.line_added.connect(_on_line)


func _ready() -> void:
	name = "Chat"
	custom_minimum_size = Vector2(240, 132)
	var box := UiKit.vbox(2)
	add_child(box)
	for key in ["CHAT_TAB_GENERAL", "CHAT_TAB_FACTION", "CHAT_TAB_SYSTEM"]:
		_tab_bar.add_tab(key)
	_tab_bar.tab_changed.connect(func(_i: int) -> void: _refresh())
	_tab_bar.add_theme_font_size_override("font_size", UiTheme.size("font_small"))
	box.add_child(_tab_bar)
	_log.bbcode_enabled = true
	_log.scroll_following = true
	_log.add_theme_font_size_override("normal_font_size", UiTheme.size("font_small"))
	_log.meta_clicked.connect(_on_meta)
	_log.auto_translate_mode = Node.AUTO_TRANSLATE_MODE_DISABLED
	_log_area.size_flags_vertical = Control.SIZE_EXPAND_FILL
	_log_area.add_child(_log)
	_log_area.resized.connect(_fit_lines)
	_log.gui_input.connect(_on_log_input)
	box.add_child(_log_area)
	_fit_lines()
	input.name = "ChatInput"
	input.max_length = ChatController.MAX_LENGTH
	input.visible = false
	input.placeholder_text = "CHAT_PLACEHOLDER"
	input.tooltip_text = "CHAT_COMMANDS"
	input.text_submitted.connect(_on_submit)
	input.text_changed.connect(func(_text: String) -> void: Audio.play("ui_type"))
	box.add_child(input)
	_menu.add_item("CHAT_MENU_WHISPER", 0)
	_menu.add_item("CHAT_MENU_REPORT", 1)
	_menu.id_pressed.connect(_on_menu)
	add_child(_menu)


func _line_height() -> int:
	return int(_log.get_theme_font("normal_font").get_height(_log.get_theme_font_size("normal_font_size"))) \
		+ _log.get_theme_constant("line_separation")


## The text is as high as a number of whole lines and scrolls by whole lines,
## so that none is ever cut.
func _fit_lines() -> void:
	var line := _line_height()
	var height := floorf(_log_area.size.y / line) * line
	_log.position = Vector2(0, _log_area.size.y - height)
	_log.size = Vector2(_log_area.size.x, height)
	_log.get_v_scroll_bar().step = line


## The usual step of the wheel is less than a line: it would not move.
func _on_log_input(event: InputEvent) -> void:
	if event is InputEventMouseButton and event.button_index in [MOUSE_BUTTON_WHEEL_UP, MOUSE_BUTTON_WHEEL_DOWN]:
		if event.pressed:
			_log.get_v_scroll_bar().value += _line_height() * (-1 if event.button_index == MOUSE_BUTTON_WHEEL_UP else 1)
		_log.accept_event()


func open_input(prefill: String = "") -> void:
	input.visible = true
	input.text = prefill
	input.grab_focus()
	input.caret_column = input.text.length()


func is_typing() -> bool:
	return input.visible and input.has_focus()


func _unhandled_key_input(event: InputEvent) -> void:
	# Only Enter opens the chat ("ui_accept" also includes Space, which is for playing).
	if not input.visible and UiKit.is_enter(event):
		open_input()
		get_viewport().set_input_as_handled()
	elif input.visible and event.is_action_pressed("ui_cancel"):
		input.visible = false
		input.release_focus()
		get_viewport().set_input_as_handled()


func _on_submit(text: String) -> void:
	controller.submit(text)
	input.text = ""
	input.visible = false
	input.release_focus()


func _on_line(line: Dictionary) -> void:
	for tab in ChatController.tabs_for(line):
		_lines[tab].append(line)
		if _lines[tab].size() > MAX_LINES:
			_lines[tab].pop_front()
	_refresh()


func _refresh() -> void:
	_log.clear()
	for line in _lines[TABS[_tab_bar.current_tab]]:
		_log.append_text(_format(line) + "\n")


func _format(line: Dictionary) -> String:
	var color := UiTheme.color(COLOR_TOKENS.get(line["chat_type"], "chat_say"))
	var text: String = line["text"].replace("[", "[lb]")
	if line["sender"] != "" and line["message_id"] != 0:
		var linked := "[url=%d]%s[/url]" % [line["message_id"], line["sender"]]
		text = text.replace(line["sender"], linked)  # first occurrence is the name
	return "[color=#%s]%s[/color]" % [color.to_html(false), text]


func _on_meta(meta: Variant) -> void:
	for line in controller.history:
		if str(line["message_id"]) == str(meta):
			_menu_line = line
			_menu.position = Vector2i(get_global_mouse_position()) + get_window().position
			_menu.popup()
			return


func _on_menu(id: int) -> void:
	if _menu_line.is_empty():
		return
	if id == 0:
		open_input("/w %s " % _menu_line["sender"])
	else:
		controller.report(_menu_line["message_id"])
