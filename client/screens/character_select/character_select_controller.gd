class_name CharacterSelectController
extends RefCounted
## Character selection logic (02-personajes.md, R1-R4, R18-R24, R28-R35):
## list, delete (typing BORRAR) and enter the world.

signal characters_received(characters: Array, last_guid: int)
signal status_changed(text_key: String, is_error: bool)
signal entered_world(character: Dictionary, position: Dictionary)
signal first_login_intro(race_id: int, intro_text_id: int)

const DELETE_WORD := "BORRAR"
const DELETE_TEXT := {
	Opcodes.CharDeleteResult.CHAR_DELETE_FAILED: "CHAR_DELETE_FAILED",
	Opcodes.CharDeleteResult.CHAR_DELETE_FAILED_GUILD_LEADER: "CHAR_DELETE_FAILED_GUILD_LEADER",
	Opcodes.CharDeleteResult.CHAR_DELETE_FAILED_BATTLE: "CHAR_DELETE_FAILED_BATTLE",
}
const LOGIN_TEXT := {
	Opcodes.CharLoginFailure.LOGIN_NO_CHARACTER: "CHAR_LOGIN_NO_CHARACTER",
	Opcodes.CharLoginFailure.LOGIN_CHARACTER_BANNED: "CHAR_LOGIN_BANNED",
	Opcodes.CharLoginFailure.LOGIN_RENAME_REQUIRED: "CHAR_LOGIN_RENAME_REQUIRED",
	Opcodes.CharLoginFailure.LOGIN_TIMEOUT: "CHAR_LOGIN_TIMEOUT",
	Opcodes.CharLoginFailure.LOGIN_ERROR: "CHAR_LOGIN_ERROR",
}

var world: Transport
var characters: Array = []
var busy := false
var log_event: Callable = func(_event: String, _fields: Dictionary) -> void: pass

var _dispatcher := PacketDispatcher.new()
var _entering := {}
var _waiting_list := false


func _init(world_connection: Transport) -> void:
	world = world_connection
	_dispatcher.state = Opcodes.STATE_AUTHENTICATED
	_dispatcher.register(Opcodes.SMSG_CHAR_ENUM, _on_enum)
	_dispatcher.register(Opcodes.SMSG_CHAR_DELETE, _on_delete)
	_dispatcher.register(Opcodes.SMSG_LOGIN_VERIFY_WORLD, _on_verify_world)
	_dispatcher.register(Opcodes.SMSG_CHARACTER_LOGIN_FAILED, _on_login_failed)
	_dispatcher.register(Opcodes.SMSG_FIRST_LOGIN_INTRO, _on_intro)
	world.packet_received.connect(_dispatcher.dispatch)


## The server answers CMSG_CHAR_ENUM at most once every 2 s (02, R1) and
## ignores the rest without saying so: a refresh too soon after the last one
## waits, and a request without an answer is repeated until the list arrives.
const ENUM_INTERVAL_MS := 2100
static var _last_enum_msec := -100000


func refresh() -> void:
	_dispatcher.log_event = log_event
	while _wait_msec() > 0:  # a timer runs out early in the long frame after a stall
		await Engine.get_main_loop().create_timer(_wait_msec() / 1000.0).timeout
	_waiting_list = true
	_ask_list()


func _wait_msec() -> int:
	return _last_enum_msec + ENUM_INTERVAL_MS - Time.get_ticks_msec()


func _ask_list() -> void:
	_last_enum_msec = Time.get_ticks_msec()
	world.send_fields(Opcodes.CMSG_CHAR_ENUM, {})
	_check_list_later()


func _check_list_later() -> void:
	Engine.get_main_loop().create_timer(maxi(_wait_msec(), 1) / 1000.0).timeout.connect(_check_list)


func _check_list() -> void:
	if not _waiting_list or not world.is_open():
		return
	if _wait_msec() > 0:
		_check_list_later()
		return
	log_event.call("character.list_retry", {"waited_ms": Time.get_ticks_msec() - _last_enum_msec})
	_ask_list()


## Only characters that can be played (not deleted, not banned); without a
## list there is none.
func playable(character: Dictionary) -> bool:
	return not character.is_empty() and character["purge_at"] == 0 and character["banned"] == 0


func enter(character: Dictionary) -> void:
	if busy or not playable(character):
		return
	busy = true
	_entering = character
	status_changed.emit("CHAR_ENTERING", false)
	world.send_fields(Opcodes.CMSG_PLAYER_LOGIN, {"guid": character["guid"]})


## The player must type BORRAR; anything else never reaches the server.
func delete(character: Dictionary, confirmation: String) -> void:
	if busy:
		return
	if confirmation.strip_edges() != DELETE_WORD:
		status_changed.emit("CHAR_DELETE_TYPE_WORD", true)
		return
	busy = true
	world.send_fields(Opcodes.CMSG_CHAR_DELETE, {"guid": character["guid"], "confirmation": DELETE_WORD})


func _on_enum(fields: Dictionary) -> void:
	if not _waiting_list:
		return  # the answer to a repeated request: the list is already on screen
	_waiting_list = false
	characters = fields["characters"]
	characters_received.emit(characters, fields["last_guid"])


func _on_delete(fields: Dictionary) -> void:
	busy = false
	if fields["result"] == Opcodes.CharDeleteResult.CHAR_DELETE_SUCCESS:
		status_changed.emit("CHAR_DELETED_RESTORABLE" if fields["purge_at"] > 0 else "CHAR_DELETED", false)
		refresh()
	else:
		status_changed.emit(DELETE_TEXT.get(fields["result"], "CHAR_DELETE_FAILED"), true)


func _on_verify_world(fields: Dictionary) -> void:
	busy = false
	_dispatcher.state = Opcodes.STATE_IN_WORLD
	log_event.call("world.entered", {"guid": _entering.get("guid", 0), "map_id": fields["map_id"]})
	entered_world.emit(_entering, fields)


func _on_login_failed(fields: Dictionary) -> void:
	busy = false
	status_changed.emit(LOGIN_TEXT.get(fields["reason"], "CHAR_LOGIN_ERROR"), true)


func _on_intro(fields: Dictionary) -> void:
	first_login_intro.emit(fields["race_id"], fields["intro_text_id"])
