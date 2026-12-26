class_name PrivacyController
extends RefCounted
## What the others can know of us (15, 18 and 20) and the chat channels we are
## in (14). The server keeps it and says how it is: nothing here is supposed.

signal changed
signal message(text: String, color_token: String)

enum Option { APPEAR_OFFLINE, HIDE_INGAME, HIDE_PUBLIC, CHRONICLE }

## The ones of the server (s14_chat/channels.json): the one of the faction is
## no channel to join, but a type of message.
const CHANNELS := [ChatController.CHANNEL_GENERAL, ChatController.CHANNEL_TRADE, ChatController.CHANNEL_DEFENSE, ChatController.CHANNEL_LFG]
const UNKNOWN := -1  # the server has not said it yet
## The rhythm the server accepts.
const PRIVACY_INTERVAL_MS := 5000
const CHRONICLE_INTERVAL_MS := 10000

var world: Transport
var options := {Option.APPEAR_OFFLINE: UNKNOWN, Option.HIDE_INGAME: UNKNOWN, Option.HIDE_PUBLIC: UNKNOWN, Option.CHRONICLE: UNKNOWN}
var channels := {}  # channel_id -> true if we are in it
var _privacy := PacedRequest.new(PRIVACY_INTERVAL_MS)
var _chronicle := PacedRequest.new(CHRONICLE_INTERVAL_MS)
var _wanted := {}
var _dispatcher := PacketDispatcher.new()


func _init(world_connection: Transport) -> void:
	world = world_connection
	_dispatcher.state = Opcodes.STATE_IN_WORLD
	_dispatcher.register(Opcodes.SMSG_APPEAR_OFFLINE, func(f: Dictionary) -> void: _is_now({Option.APPEAR_OFFLINE: f["enabled"]}))
	_dispatcher.register(Opcodes.SMSG_CHRONICLE_OPT_IN, func(f: Dictionary) -> void: _is_now({Option.CHRONICLE: f["enabled"]}))
	_dispatcher.register(Opcodes.SMSG_PRIVACY, func(f: Dictionary) -> void:
		_is_now({Option.HIDE_INGAME: f["hide_ingame"], Option.HIDE_PUBLIC: f["hide_public"]}))
	_dispatcher.register(Opcodes.SMSG_CHANNEL_NOTIFY, _on_channel)
	_dispatcher.listen(world)


## Leaving the world: stops listening to the server.
func close() -> void:
	_privacy.cancel()
	_chronicle.cancel()
	_dispatcher.close()


## Goes out at once or not at all: a change of mind that waited its turn could
## be lost on leaving, with our name already in the chronicle.
func set_option(option: Option, on: bool) -> void:
	if can_change(option):
		_wanted[option] = int(on)
		match option:
			Option.APPEAR_OFFLINE: world.send_fields(Opcodes.CMSG_SET_APPEAR_OFFLINE, {"enabled": int(on)})
			Option.CHRONICLE: _ask(_chronicle, _send_chronicle)
			_: _ask(_privacy, _send_privacy)
	changed.emit()


func _ask(request: PacedRequest, send: Callable) -> void:
	request.ask(send)
	request.when_free(changed.emit)


## The server takes each one every so often, and the public one only once.
func can_change(option: Option) -> bool:
	if options[option] == UNKNOWN or pending(option):
		return false
	match option:
		Option.APPEAR_OFFLINE: return true
		Option.CHRONICLE: return _chronicle.wait_ms() == 0
		Option.HIDE_PUBLIC when options[option] == 1: return false  # 20, R20
	return _privacy.wait_ms() == 0


## What the server has, or what it has just been asked for.
func value(option: Option) -> int:
	return _wanted.get(option, options[option])


## Asked for, and the server has not answered yet.
func pending(option: Option) -> bool:
	return _wanted.has(option)


func set_channel(channel_id: int, inside: bool) -> void:
	world.send_fields(Opcodes.CMSG_JOIN_CHANNEL if inside else Opcodes.CMSG_LEAVE_CHANNEL, {"channel_id": channel_id})


func _send_privacy() -> void:
	world.send_fields(Opcodes.CMSG_SET_PRIVACY, {"hide_public": value(Option.HIDE_PUBLIC), "hide_ingame": value(Option.HIDE_INGAME)})


func _send_chronicle() -> void:
	world.send_fields(Opcodes.CMSG_SET_CHRONICLE_OPT_IN, {"enabled": value(Option.CHRONICLE)})


func _is_now(values: Dictionary) -> void:
	for option: int in values:
		options[option] = values[option]
		_wanted.erase(option)
	changed.emit()


func _on_channel(f: Dictionary) -> void:
	match f["notify"]:
		Opcodes.ChatChannelNotify.CHANNEL_JOINED:
			channels[f["channel_id"]] = true
		Opcodes.ChatChannelNotify.CHANNEL_LEFT:
			channels[f["channel_id"]] = false
		Opcodes.ChatChannelNotify.CHANNEL_NOT_MEMBER:
			channels[f["channel_id"]] = false
			message.emit(ChatController.tr_format("CHANNEL_NOT_MEMBER", {"channel": TranslationServer.translate(ChatController.CHANNEL_NAMES.get(f["channel_id"], "CHAT_CHANNEL_GENERAL"))}), "error")
	changed.emit()
