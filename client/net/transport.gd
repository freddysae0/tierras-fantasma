class_name Transport
extends RefCounted
## Common interface of the connection to a server. The rest of the client
## only talks to this; the implementation is TransportEnet (the real one) or
## TransportMock (development and tests, never exported).
##
## Call poll() every frame: signals are emitted from poll(), except
## close(), which emits disconnected(LOCAL_CLOSE) at once.

signal connected
## [param reason]: LOCAL_CLOSE (we called close()), "server_closed", "timeout",
## "no_answer" (the server fell silent), "refused", "protocol_error"…
signal disconnected(reason: String)
signal packet_received(opcode: int, payload: PackedByteArray)

## ENet channels (see docs/arquitectura/cliente.md, "Decisiones").
const CHANNEL_RELIABLE := 0  # ordered and reliable: login, chat, inventory…
const CHANNEL_MOVEMENT := 1  # unreliable, sequenced: what the server sends often (MOVE_ACK, MOVE_UPDATE)
const CHANNEL_COUNT := 2

## Reason given when the client itself closes the connection.
const LOCAL_CLOSE := "local_close"

## Counters for the F3 overlay and the logs.
var packets_sent := 0
var packets_received := 0


func connect_to(_host: String, _port: int) -> Error:
	return ERR_UNAVAILABLE


func send(_opcode: int, _payload: PackedByteArray, _channel: int = CHANNEL_RELIABLE) -> void:
	pass


## Convenience: serialises the fields with PacketCodec and sends.
func send_fields(opcode: int, fields: Dictionary, channel: int = CHANNEL_RELIABLE) -> void:
	send(opcode, PacketCodec.write_fields(opcode, fields), channel)


func poll() -> void:
	pass


func close() -> void:
	pass


func is_open() -> bool:
	return false
