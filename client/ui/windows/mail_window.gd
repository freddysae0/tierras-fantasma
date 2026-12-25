class_name MailWindow
extends GameWindow
## The mailbox (11): the letters on the left, the chosen one on the right with
## its items and money to take.

var mail: MailController
var inventory: InventoryState
var _selected := 0
var _letters := UiKit.vbox(2)
var _letter := UiKit.vbox(4)
var _status := UiKit.label("", "Status")


func _init() -> void:
	super("MAIL_TITLE", Vector2(480, 180))
	name = "MailWindow"


func setup(controller: MailController, inv: InventoryState) -> void:
	mail = controller
	inventory = inv
	controller.opened.connect(func() -> void:
		UiKit.show_status(_status, "", false)
		open())
	controller.changed.connect(_refresh)
	controller.result.connect(func(key: String, ok: bool) -> void: UiKit.show_status(_status, "" if ok else key, not ok))
	inv.template_arrived.connect(func(_e: int) -> void: _refresh())


func _ready() -> void:
	super()
	var columns := UiKit.hbox(12)
	_letters.custom_minimum_size.x = 190
	_letter.custom_minimum_size.x = 260
	columns.add_child(_letters)
	columns.add_child(_letter)
	body.add_child(columns)
	_status.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	body.add_child(_status)


func _on_open() -> void:
	_rebuild()


func _refresh() -> void:
	if visible:
		_rebuild()


func _rebuild() -> void:
	for child in _letters.get_children() + _letter.get_children():
		child.queue_free()
	if mail.mails.is_empty():
		_letters.add_child(UiKit.label("MAIL_EMPTY"))
		return
	var chosen := {}
	for m in mail.mails:
		if m["mail_id"] == _selected:
			chosen = m
	if chosen.is_empty():
		chosen = mail.mails[0]
		_selected = chosen["mail_id"]
	for m in mail.mails:
		var has_more: bool = m["money"] > 0 or not mail.attachments_of(m["mail_id"]).is_empty()
		var subject := ("* " if has_more else "") + MailController.text_of(m["subject"])
		var b := UiKit.dynamic_button(UiKit.shortened(subject, get_theme_default_font(), 174), func() -> void:
			_selected = m["mail_id"]
			_rebuild())
		b.alignment = HORIZONTAL_ALIGNMENT_LEFT
		b.toggle_mode = true
		b.button_pressed = m["mail_id"] == _selected
		b.tooltip_text = subject
		_letters.add_child(b)
	_show(chosen)


func _show(m: Dictionary) -> void:
	var title := UiKit.dynamic_label()
	title.text = MailController.text_of(m["subject"])
	UiKit.color_text(title, UiTheme.on_paper("gold"))
	title.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	_letter.add_child(title)
	if m["body"] != "":
		var text := UiKit.dynamic_label()
		text.text = MailController.text_of(m["body"])
		text.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
		_letter.add_child(text)
	var expires := UiKit.dynamic_label()
	expires.text = tr("MAIL_EXPIRES").format({"days": ceili(m["expires_in_s"] / 86400.0)})
	UiKit.color_text(expires, UiTheme.on_paper("text_dim"))
	_letter.add_child(expires)
	var items := mail.attachments_of(m["mail_id"])
	if m["money"] > 0:
		_letter.add_child(UiKit.dynamic_button(tr("MAIL_TAKE").format({"what": LootController.format_money(m["money"])}), mail.take_money.bind(m["mail_id"])))
	for a in items:
		var t := inventory.template(a["item_entry"])
		var b := UiKit.dynamic_button(tr("MAIL_TAKE").format({"what": t.get("name", tr("BAGS_LOADING_ITEM")) + (" ×%d" % a["count"] if a["count"] > 1 else "")}),
			mail.take_item.bind(m["mail_id"], a["attachment_id"]))
		b.expand_icon = true
		b.add_theme_constant_override("icon_max_width", 20)
		if t.get("icon_key", "") != "":
			IconStore.give(t["icon_key"], b.set_button_icon)
		_letter.add_child(b)
	if m["money"] == 0 and items.is_empty():
		_letter.add_child(UiKit.button("MAIL_DELETE", mail.delete.bind(m["mail_id"]), "Delete"))
