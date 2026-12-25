class_name LocalPlayer
extends RefCounted
## Our own character: client-side prediction and server reconciliation
## (docs/arquitectura/cliente.md, "Movimiento libre").
##
## Every 50 ms tick: read the direction, apply Movement.step at once
## (prediction), remember the input with its sequence number and send it.
## When SMSG_MOVE_ACK arrives: start from the server's position and re-apply
## the inputs it has not processed yet (reconciliation).
##
## Ticks are slower than frames, so the character is drawn between the last two
## positions (drawn_position()): it moves in every frame, one tick behind.

## Corrections smaller than this (tiles) are not counted.
const CORRECTION_EPSILON := 0.02
## After a slow frame, catch up at most this many ticks: a bigger burst would
## be dropped by the server and corrected back here.
const MAX_TICKS_PER_FRAME := 3
## Inputs the server can owe us an answer for: what its queue holds (21,
## Movement.MaxQueuedInputs). If it stalls we wait instead of piling up inputs
## that it would throw away.
const MAX_UNANSWERED := 10
## Inputs the server takes in a second (21, Movement.MaxInputsPerSecond); it
## drops the rest without a word. After a stall it reads together all the ones
## that were waiting, so they count until a second after their answer.
const MAX_PER_SECOND := 30
## While waiting, one input now and then: the last answer may have been lost.
const RETRY_SECONDS := 0.5
## A correction smaller than this (tiles) is smoothed on screen; a bigger one
## is shown at once.
const SMOOTH_CORRECTION_LIMIT := 2.0
## How fast a smoothed correction fades (per second).
const SMOOTH_CORRECTION_RATE := 12.0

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
var _ignore_until_sequence := -1  # none: before the first step the server says 0
var _tick_time := 0.0
var _waiting_time := 0.0
var _clock := 0.0
var _answered_at: Array[float] = []  # of the inputs answered in the last second
var _previous_position := Vector2.ZERO
## What is left to smooth of the last corrections (drawn minus predicted).
var _drawn_offset := Vector2.ZERO


func _init(start: Vector2, move_speed: float, start_facing: int = 0) -> void:
	position = start
	_previous_position = start
	speed = move_speed
	facing = start_facing


## One frame: runs the ticks that are due, asking [param read_direction]
## (func() -> int, 0-8) for the input of each one.
func advance(delta: float, read_direction: Callable) -> void:
	_drawn_offset *= exp(-SMOOTH_CORRECTION_RATE * delta)
	_tick_time = minf(_tick_time + delta, Movement.TICK_SECONDS * MAX_TICKS_PER_FRAME)
	_waiting_time += delta
	_clock += delta
	while not _answered_at.is_empty() and _clock - _answered_at[0] > 1.0:
		_answered_at.pop_front()
	# The margin keeps two frames of half a tick from adding up to a bit less than one.
	while _tick_time >= Movement.TICK_SECONDS - 0.000001:
		if (pending.size() >= MAX_UNANSWERED and _waiting_time < RETRY_SECONDS) \
				or pending.size() + _answered_at.size() >= MAX_PER_SECOND:
			_tick_time = Movement.TICK_SECONDS  # ready to go on as soon as it answers
			_previous_position = position
			return
		_tick_time = maxf(0.0, _tick_time - Movement.TICK_SECONDS)
		_waiting_time = 0.0
		tick(read_direction.call())


## Where to draw the character now.
func drawn_position() -> Vector2:
	var t := clampf(_tick_time / Movement.TICK_SECONDS, 0.0, 1.0)
	return _previous_position.lerp(position, t) + _drawn_offset


## One fixed tick with the current input direction (0-8).
func tick(direction: int) -> void:
	_previous_position = position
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


## The server says where it has us now, without saying up to which input (when we
## come back to life). It still has the ones without an answer waiting, and will
## apply them from there: so do we, and nothing jumps.
func settle(at: Vector2) -> void:
	_start_from(at)


## Forgets the inputs nobody is going to answer (a corpse's are refused).
func forget_inputs() -> void:
	_forget_pending(pending.size())


## A teleport: new position, no pending inputs, prediction starts again.
## Acknowledgements of older inputs that still arrive are ignored.
func teleport(to: Vector2, new_facing: int) -> void:
	position = to
	_previous_position = to
	_drawn_offset = Vector2.ZERO
	facing = new_facing
	_forget_pending(pending.size())
	_ignore_until_sequence = sequence
	_last_direction = 0


func _forget_pending(count: int) -> void:
	for i in count:
		pending.pop_front()
		_answered_at.append(_clock)


func acknowledge(ack_sequence: int, server_position: Vector2, server_speed: float) -> void:
	# An ACK older than the last one applied (it can come by the unreliable
	# channel, 21) or from before a teleport: ignore it. The same sequence again
	# is something carrying us (the push of a boss) while we send no inputs.
	if ack_sequence < _last_acknowledged:
		return
	# After a teleport and before the first step, a push has an old sequence
	# too: it is told apart because it is next to us, not where we came from.
	if ack_sequence <= _ignore_until_sequence and position.distance_to(server_position) > SMOOTH_CORRECTION_LIMIT:
		return
	_last_acknowledged = ack_sequence
	# The ACK carries the effective speed of that input (base × run or swim
	# factor in v2): keep the base, the replay applies each input's factor.
	var factor := 1.0
	while not pending.is_empty() and pending[0][0] <= ack_sequence:
		if pending[0][0] == ack_sequence:
			factor = pending[0][3]
		_forget_pending(1)
	if server_speed >= 0.0 and factor > 0.0:  # 0: rooted
		speed = server_speed / factor
	_start_from(server_position)


## The good position of the server, plus the inputs it has not applied yet.
func _start_from(server_position: Vector2) -> void:
	var predicted := position
	var replayed := server_position
	var water: Callable = is_water if Movement.rules_v2() else Callable()
	for input in pending:
		replayed = Movement.step(replayed, input[1], speed, is_walkable, Movement.TICK_SECONDS, input[2], water)
	position = replayed
	last_correction = predicted.distance_to(replayed)
	var correction := replayed - predicted
	_previous_position += correction
	if last_correction <= SMOOTH_CORRECTION_LIMIT:
		_drawn_offset -= correction
	else:
		_drawn_offset = Vector2.ZERO
	if last_correction > CORRECTION_EPSILON:
		corrections += 1
