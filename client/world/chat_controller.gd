class_name ChatController
extends RefCounted
## Chat logic (14-chat.md): reads what the player types (slash commands),
## sends CMSG_MESSAGECHAT, and turns SMSG_MESSAGECHAT and the chat errors into
## lines for the chat frame. The server filters, limits and decides who
## receives each message; the client only shows.
##
## Commands (WoW-style): /s say, /y yell, /e emote, /w Name whisper,
## /r reply to the last whisper, /1 general channel, /2 trade, /4 looking for
## group, /f faction channel, /p party, /g guild.
## Without a command, the last type used ("sticky", like WoW).

signal line_added(line: Dictionary)
signal error(text_key: String)

const MAX_LENGTH := 255
## chat_channel_template ids (order of the codes in 14-chat.md).
const CHANNEL_GENERAL := 1
const CHANNEL_TRADE := 2
const CHANNEL_DEFENSE := 3
const CHANNEL_LFG := 4
const CHANNEL_FACTION := 5
const CHANNEL_NAMES := {1: "CHAT_CHANNEL_GENERAL", 2: "CHAT_CHANNEL_TRADE", 3: "CHAT_CHANNEL_DEFENSE",
	4: "CHAT_CHANNEL_LFG", 5: "CHAT_CHANNEL_FACTION"}
## What those who are near hear, and so they look at who says it.
const OUT_LOUD := [Opcodes.ChatMsgType.CHAT_MSG_SAY, Opcodes.ChatMsgType.CHAT_MSG_YELL, Opcodes.ChatMsgType.CHAT_MSG_EMOTE]
## Lines made by the client itself (server notices, errors, XP…): not a
## protocol type, so a value no ChatMsgType uses.
const SYSTEM := -1

var world: Transport
var sticky := {"chat_type": Opcodes.ChatMsgType.CHAT_MSG_SAY, "target_name": "", "channel_id": 0}
var last_whisper_from := ""
## message_id of every line received, so it can be reported.
var history: Array[Dictionary] = []

var _dispatcher := PacketDispatcher.new()


func _init(world_connection: Transport) -> void:
	world = world_connection
	_dispatcher.state = Opcodes.STATE_IN_WORLD
	_dispatcher.register(Opcodes.SMSG_MESSAGECHAT, _on_message)
	_dispatcher.register(Opcodes.SMSG_CHAT_PLAYER_NOT_AVAILABLE, func(f: Dictionary) -> void:
		_system(tr_format("CHAT_PLAYER_NOT_AVAILABLE", {"name": f["target_name"]})))
	_dispatcher.register(Opcodes.SMSG_CHAT_RESTRICTED, func(f: Dictionary) -> void:
		error.emit(Opcodes.ChatRestriction.find_key(f["reason"])))
	_dispatcher.register(Opcodes.SMSG_REPORT_RESULT, func(f: Dictionary) -> void:
		_system(TranslationServer.translate(Opcodes.ReportResult.find_key(f["result"]))))
	_dispatcher.register(Opcodes.SMSG_SERVER_MESSAGE, _on_server_message)
	_dispatcher.listen(world)


## Leaving the world: stops listening to the server.
func close() -> void:
	_dispatcher.close()


## Parses what the player typed. Returns the CMSG_MESSAGECHAT fields, or
## {"error": key}. An empty message returns {}.
func parse(input: String) -> Dictionary:
	var text := input.strip_edges()
	if text.is_empty():
		return {}
	var message := sticky.duplicate()
	if text.begins_with("/"):
		var space := text.find(" ")
		var command := (text if space == -1 else text.substr(0, space)).to_lower()
		var rest := "" if space == -1 else text.substr(space + 1).strip_edges()
		match command:
			"/s", "/decir":
				message = {"chat_type": Opcodes.ChatMsgType.CHAT_MSG_SAY, "target_name": "", "channel_id": 0}
			"/y", "/gritar":
				message = {"chat_type": Opcodes.ChatMsgType.CHAT_MSG_YELL, "target_name": "", "channel_id": 0}
			"/e", "/me":
				message = {"chat_type": Opcodes.ChatMsgType.CHAT_MSG_EMOTE, "target_name": "", "channel_id": 0}
			"/1", "/general":
				message = {"chat_type": Opcodes.ChatMsgType.CHAT_MSG_CHANNEL, "target_name": "", "channel_id": CHANNEL_GENERAL}
			"/2", "/comercio":
				message = {"chat_type": Opcodes.ChatMsgType.CHAT_MSG_CHANNEL, "target_name": "", "channel_id": CHANNEL_TRADE}
			"/4", "/buscar":
				message = {"chat_type": Opcodes.ChatMsgType.CHAT_MSG_CHANNEL, "target_name": "", "channel_id": CHANNEL_LFG}
			"/p", "/grupo":
				message = {"chat_type": Opcodes.ChatMsgType.CHAT_MSG_PARTY, "target_name": "", "channel_id": 0}
			"/g", "/hermandad":
				message = {"chat_type": Opcodes.ChatMsgType.CHAT_MSG_GUILD, "target_name": "", "channel_id": 0}
			"/f", "/faccion", "/facción":
				message = {"chat_type": Opcodes.ChatMsgType.CHAT_MSG_FACTION, "target_name": "", "channel_id": 0}
			"/w", "/susurrar":
				var parts := rest.split(" ", false, 1)
				if parts.size() < 2:
					return {"error": "CHAT_WHISPER_USAGE"}
				message = {"chat_type": Opcodes.ChatMsgType.CHAT_MSG_WHISPER, "target_name": parts[0], "channel_id": 0}
				rest = parts[1]
			"/r", "/responder":
				if last_whisper_from.is_empty():
					return {"error": "CHAT_RESTRICTED_NO_REPLY_TARGET"}
				message = {"chat_type": Opcodes.ChatMsgType.CHAT_MSG_WHISPER, "target_name": last_whisper_from, "channel_id": 0}
			_:
				return {"error": "CHAT_UNKNOWN_COMMAND"}
		text = rest
		sticky = message.duplicate()
		if text.is_empty():
			return {}
	if text.length() > MAX_LENGTH:
		return {"error": "CHAT_RESTRICTED_TOO_LONG"}
	message["text"] = text
	return message


## Sends what the player typed; returns false if nothing was sent.
func submit(input: String) -> bool:
	var message := parse(input)
	if message.is_empty():
		return false
	if message.has("error"):
		error.emit(message["error"])
		return false
	world.send_fields(Opcodes.CMSG_MESSAGECHAT, message)
	return true


## Reports the sender of a line (19, CMSG_REPORT_PLAYER) with the line as comment.
func report(message_id: int) -> void:
	for line in history:
		if line["message_id"] == message_id and line.get("sender_guid", 0) != 0:
			world.send_fields(Opcodes.CMSG_REPORT_PLAYER, {"target_guid": line["sender_guid"],
				"category": Opcodes.ReportCategory.REPORT_CAT_HARASSMENT, "comment": line["raw_text"]})
			return


## Which tab shows a line: every line goes to General; faction lines also to
## Faction; system lines also to System.
static func tabs_for(line: Dictionary) -> Array[String]:
	var tabs: Array[String] = ["general"]
	if line["chat_type"] == Opcodes.ChatMsgType.CHAT_MSG_FACTION:
		tabs.append("faction")
	if line["chat_type"] == SYSTEM:
		tabs.append("system")
	return tabs


func _on_message(f: Dictionary) -> void:
	if f["chat_type"] == Opcodes.ChatMsgType.CHAT_MSG_WHISPER:
		last_whisper_from = f["sender_name"]
	var key := "CHAT_FMT_%s" % Opcodes.ChatMsgType.find_key(f["chat_type"])
	var channel := TranslationServer.translate(CHANNEL_NAMES.get(f["channel_id"], "CHAT_CHANNEL_GENERAL"))
	var line := {"message_id": f["message_id"], "chat_type": f["chat_type"], "channel_id": f["channel_id"],
		"sender": f["sender_name"], "text": tr_format(key, {"name": f["sender_name"], "text": f["text"], "channel": channel}),
		"gm": f["sender_flags"] & 1 != 0, "sender_guid": f["sender_guid"], "raw_text": f["text"]}
	history.append(line)
	if history.size() > 500:
		history.pop_front()
	line_added.emit(line)


func _on_server_message(f: Dictionary) -> void:
	_system(f["text"])


func _system(text: String) -> void:
	line_added.emit({"message_id": 0, "chat_type": SYSTEM, "channel_id": 0, "sender": "", "text": text, "gm": false})


static func tr_format(key: String, values: Dictionary) -> String:
	return TranslationServer.translate(key).format(values)
