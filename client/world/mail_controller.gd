class_name MailController
extends RefCounted
## The mail (11, R25-R31): letters of the game with items and money, read and
## emptied at a mailbox. The server has no letters between players yet.

signal unread_changed(unread: int)
signal opened
signal changed
signal result(text_key: String, ok: bool)

## npc_flags of a creature template that is a mailbox (08).
const MAILBOX_FLAG := 1 << 12
## Tiles from which a mailbox opens (Economy.MailboxRange of the server).
const RANGE := 3.0

var world: Transport
var unread := 0
var mails: Array = []
var attachments: Array = []
var mailbox_guid := 0
var _opening := false
var _next_request := 0
var _dispatcher := PacketDispatcher.new()


func _init(world_connection: Transport) -> void:
	world = world_connection
	_dispatcher.state = Opcodes.STATE_IN_WORLD
	_dispatcher.register(Opcodes.SMSG_NEW_MAIL, func(f: Dictionary) -> void:
		unread = f["unread"]
		unread_changed.emit(unread))
	_dispatcher.register(Opcodes.SMSG_MAIL_LIST, func(f: Dictionary) -> void:
		mails = f["mails"]
		attachments = f["attachments"]
		if unread != 0:  # the server takes them all as read
			unread = 0
			unread_changed.emit(0)
		if _opening:
			_opening = false
			opened.emit()
		changed.emit())
	_dispatcher.register(Opcodes.SMSG_MAIL_RESULT, func(f: Dictionary) -> void:
		var ok: bool = f["result"] == Opcodes.MailResult.MAIL_OK
		result.emit(Opcodes.MailResult.find_key(f["result"]), ok)
		if ok:
			refresh())
	_dispatcher.listen(world)


## Leaving the world: stops listening to the server.
func close() -> void:
	_dispatcher.close()


static func is_mailbox(template: Dictionary) -> bool:
	return int(template.get("npc_flags", 0)) & MAILBOX_FLAG != 0


func open(guid: int) -> void:
	mailbox_guid = guid
	_opening = true
	refresh()


func refresh() -> void:
	world.send_fields(Opcodes.CMSG_GET_MAIL_LIST, {"mailbox_guid": mailbox_guid})


func attachments_of(mail_id: int) -> Array:
	return attachments.filter(func(a: Dictionary) -> bool: return a["mail_id"] == mail_id)


func take_item(mail_id: int, attachment_id: int) -> void:
	world.send_fields(Opcodes.CMSG_MAIL_TAKE_ITEM, {"request_id": _request_id(), "mailbox_guid": mailbox_guid, "mail_id": mail_id, "attachment_id": attachment_id})


func take_money(mail_id: int) -> void:
	world.send_fields(Opcodes.CMSG_MAIL_TAKE_MONEY, {"request_id": _request_id(), "mailbox_guid": mailbox_guid, "mail_id": mail_id})


func delete(mail_id: int) -> void:
	world.send_fields(Opcodes.CMSG_MAIL_DELETE, {"request_id": _request_id(), "mailbox_guid": mailbox_guid, "mail_id": mail_id})


## The letters of the game carry a key of our texts ("mail.loot_overflow").
static func text_of(server_text: String) -> String:
	if not server_text.begins_with("mail."):
		return server_text
	var key := server_text.to_upper().replace(".", "_")
	var text := String(TranslationServer.translate(key))
	return text if text != key else String(TranslationServer.translate("MAIL_UNKNOWN_SUBJECT"))


func _request_id() -> int:
	_next_request += 1
	return _next_request
