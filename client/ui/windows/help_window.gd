class_name HelpWindow
extends GameWindow
## Help (from the Esc menu, 19): write to the moderators (one open ticket),
## see its state and answer, or close it. Also the hearthstone button (17).

var support: SupportController
var _category := OptionButton.new()
var _text := TextEdit.new()
var _status := UiKit.dynamic_label("Status")
var _send: Button
var _close_ticket: Button


func _init() -> void:
	super("HELP_TITLE", Vector2(320, 240))
	name = "HelpWindow"


func setup(controller: SupportController) -> void:
	support = controller
	controller.ticket_changed.connect(_refresh)
	controller.ticket_answered.connect(func(text: String) -> void: _status.text = tr("HELP_ANSWER") + "\n" + text)


func _ready() -> void:
	super()
	body.add_child(UiKit.label("HELP_HINT"))
	for key in ["TICKET_CAT_STUCK", "TICKET_CAT_BUG", "TICKET_CAT_HARASSMENT", "TICKET_CAT_CHEATING", "TICKET_CAT_ACCOUNT", "TICKET_CAT_CHILD_SAFETY", "TICKET_CAT_OTHER"]:
		_category.add_item(key, Opcodes.GmTicketCategory[key])
	body.add_child(_category)
	_text.custom_minimum_size = Vector2(300, 80)
	_text.placeholder_text = "HELP_PLACEHOLDER"
	body.add_child(_text)
	var row := UiKit.hbox()
	_send = UiKit.button("HELP_SEND", func() -> void:
		support.create_ticket(_category.get_selected_id(), _text.text.strip_edges())
		_text.text = "", "Send")
	row.add_child(_send)
	_close_ticket = UiKit.button("HELP_CLOSE_TICKET", func() -> void: support.delete_ticket(), "CloseTicket")
	row.add_child(_close_ticket)
	row.add_child(UiKit.button("HEARTH_USE", func() -> void: support.use_hearthstone(), "Hearth"))
	body.add_child(row)
	_status.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	_status.custom_minimum_size = Vector2(300, 0)
	body.add_child(_status)


func _on_open() -> void:
	support.get_ticket()


func _refresh(ticket: Dictionary) -> void:
	_send.disabled = not ticket.is_empty()
	_close_ticket.disabled = ticket.is_empty()
	if ticket.is_empty():
		_status.text = tr("HELP_NO_TICKET")
	else:
		_status.text = tr("HELP_TICKET").format({"id": ticket["ticket_id"], "status": tr(Opcodes.GmTicketStatus.find_key(ticket["status"])),
			"position": ticket["position_in_queue"]})
