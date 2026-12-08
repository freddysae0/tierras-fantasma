class_name PacketDispatcher
extends RefCounted
## Handler table for incoming packets, like the server's WorldSession table:
## each opcode has one handler and is only accepted from the minimum session
## state declared in opcodes.json. Anything else is dropped and logged.
## Several dispatchers can listen to one connection, each with its handlers.

enum Result { HANDLED, DROPPED_STATE, DROPPED_UNKNOWN, DROPPED_MALFORMED, NO_HANDLER }

var state := Opcodes.STATE_UNAUTHENTICATED
## Callback for log events: func(event: String, fields: Dictionary). Defaults to
## nothing so the class can be tested without the Log autoload.
var log_event: Callable = func(_event: String, _fields: Dictionary) -> void: pass

var _handlers := {}


## [param handler] receives the decoded fields: func(fields: Dictionary).
func register(opcode: int, handler: Callable) -> void:
	assert(Opcodes.is_known(opcode), "Unknown opcode 0x%04X" % opcode)
	_handlers[opcode] = handler


func dispatch(opcode: int, payload: PackedByteArray) -> Result:
	if not Opcodes.is_known(opcode):
		log_event.call("net.packet_dropped", {"opcode": "0x%04X" % opcode, "reason": "unknown"})
		return Result.DROPPED_UNKNOWN
	var name := Opcodes.name_of(opcode)
	if state < Opcodes.MIN_STATE[opcode]:
		log_event.call("net.packet_dropped", {"opcode": name, "reason": "state", "state": state})
		return Result.DROPPED_STATE
	if not _handlers.has(opcode):
		# Not an error: several dispatchers (one per screen or system) listen to
		# the same connection and each handles its own opcodes.
		return Result.NO_HANDLER
	var fields: Variant = PacketCodec.read_fields(opcode, payload)
	if fields == null:
		log_event.call("net.packet_dropped", {"opcode": name, "reason": "malformed", "size": payload.size()})
		return Result.DROPPED_MALFORMED
	_handlers[opcode].call(fields)
	return Result.HANDLED
