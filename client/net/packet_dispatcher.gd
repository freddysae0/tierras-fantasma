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
var _source: Transport


## [param handler] receives the decoded fields: func(fields: Dictionary).
func register(opcode: int, handler: Callable) -> void:
	assert(Opcodes.is_known(opcode), "Unknown opcode 0x%04X" % opcode)
	_handlers[opcode] = handler


## Receives the packets of a connection until close().
func listen(source: Transport) -> void:
	_source = source
	source.packet_received.connect(dispatch)


## Stops listening and forgets the handlers. Whoever has a dispatcher whose
## handlers are its own functions must call it when it is no longer used:
## otherwise the two keep each other alive, and listening.
func close() -> void:
	if _source != null and _source.packet_received.is_connected(dispatch):
		_source.packet_received.disconnect(dispatch)
	_source = null
	_handlers.clear()


func dispatch(opcode: int, payload: PackedByteArray) -> Result:
	if not _handlers.has(opcode):
		if not Opcodes.is_known(opcode):
			log_event.call("net.packet_dropped", {"opcode": "0x%04X" % opcode, "reason": "unknown"})
			return Result.DROPPED_UNKNOWN
		# Not an error: several dispatchers (one per screen or system) listen to
		# the same connection and each handles its own opcodes. It is what
		# happens the most: with a crowd walking, thousands of times a second.
		return Result.NO_HANDLER
	var name := Opcodes.name_of(opcode)
	if state < Opcodes.MIN_STATE[opcode]:
		log_event.call("net.packet_dropped", {"opcode": name, "reason": "state", "state": state})
		return Result.DROPPED_STATE
	var fields: Variant = PacketCodec.read_fields(opcode, payload)
	if fields == null:
		log_event.call("net.packet_dropped", {"opcode": name, "reason": "malformed", "size": payload.size()})
		return Result.DROPPED_MALFORMED
	_handlers[opcode].call(fields)
	return Result.HANDLED
