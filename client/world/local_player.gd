class_name LocalPlayer
extends RefCounted
## Our own character: client-side prediction and server reconciliation
## (docs/arquitectura/cliente.md, "Movimiento libre").
##
## Every 50 ms tick: read the direction, apply Movement.step at once
## (prediction), remember the input with its sequence number and send it.
## When SMSG_MOVE_ACK arrives: start from the server's position and re-apply
## the inputs it has not processed yet (reconciliation).

## Corrections smaller than this (tiles) are not counted.
const CORRECTION_EPSILON := 0.02

var position := Vector2.ZERO
var speed := 4.0
var facing := 0
var sequence := 0
## Inputs sent and not yet acknowledged: [sequence, direction].
var pending: Array = []
var corrections := 0
var last_correction := 0.0
## func(tile_x, tile_y) -> bool
var is_walkable: Callable = func(_x: int, _y: int) -> bool: return true
## func(tile_x, tile_y) -> bool: water tile (rules v2).
var is_water: Callable = Callable()
## Running (Shift); only used with rules v2.
var running := false
## func(opcode, fields, channel) used to send inputs.
var send: Callable = func(_opcode: int, _fields: Dictionary, _channel: int) -> void: pass

var _last_direction := 0
var _last_acknowledged := 0
var _ignore_until_sequence := 0


func _init(start: Vector2, move_speed: float, start_facing: int = 0) -> void:
	position = start
	speed = move_speed
	facing = start_facing


## One fixed tick with the current input direction (0-8).
func tick(direction: int) -> void:
	if direction == 0 and _last_direction == 0:
		return  # standing still: nothing to send
	_last_direction = direction
	sequence += 1
	var v2 := Movement.rules_v2()
	var flags := Movement.FLAG_RUN if running and v2 else 0
	var water: Callable = is_water if v2 else Callable()
	# The factor (run, swim) this tick uses: the ACK brings the effective speed,
	# and dividing by it gives back the base speed.
	var factor := Movement.speed_for(position, 1.0, flags, water)
	pending.append([sequence, direction, flags, factor])
	# Reliable channel (21): ENet drops unreliable packets at the source when it
	# detects congestion, and a lost input is a correction later. At 20 per
	# second the cost is nothing (WoW sends movement over TCP).
	var fields := {"sequence": sequence, "direction": direction}
	if v2:
		fields["flags"] = flags
	send.call(Opcodes.CMSG_MOVE_INPUT, fields, Transport.CHANNEL_RELIABLE)
	position = Movement.step(position, direction, speed, is_walkable, Movement.TICK_SECONDS, flags, water)
	facing = Movement.facing_for(direction, facing)


## A teleport: new position, no pending inputs, prediction starts again.
## Acknowledgements of older inputs that still arrive are ignored.
func teleport(to: Vector2, new_facing: int) -> void:
	position = to
	facing = new_facing
	pending.clear()
	_ignore_until_sequence = sequence
	_last_direction = 0


func acknowledge(ack_sequence: int, server_position: Vector2, server_speed: float) -> void:
	# An ACK older than the last one applied (it can come by the unreliable
	# channel, 21) or from before a teleport: ignore it.
	if ack_sequence <= _last_acknowledged or ack_sequence <= _ignore_until_sequence:
		return
	_last_acknowledged = ack_sequence
	# The ACK carries the effective speed of that input (base × run or swim
	# factor in v2): keep the base, the replay applies each input's factor.
	var factor := 1.0
	while not pending.is_empty() and pending[0][0] <= ack_sequence:
		if pending[0][0] == ack_sequence:
			factor = pending[0][3]
		pending.pop_front()
	if server_speed > 0.0 and factor > 0.0:
		speed = server_speed / factor
	var predicted := position
	var replayed := server_position
	var water: Callable = is_water if Movement.rules_v2() else Callable()
	for input in pending:
		replayed = Movement.step(replayed, input[1], speed, is_walkable, Movement.TICK_SECONDS, input[2], water)
	position = replayed
	last_correction = predicted.distance_to(replayed)
	if last_correction > CORRECTION_EPSILON:
		corrections += 1
