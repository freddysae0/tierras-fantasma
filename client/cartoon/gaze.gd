class_name Gaze
extends RefCounted
## Where the eyes of a puppet look, and when it blinks. Real eyes do not glide:
## they dart to something, stay there for a while and dart again. They look at
## what calls their attention (watch()) and, if there is nothing, they wander.
##
## The puppet moves it in the main thread (advance()) and only reads it while it
## works out its pose, which can be in another one.

## Radians: how far the eyes go to a side, and from where on something is behind.
const MOST_TURN := 1.2
const BEHIND := 1.9
const DART_SPEED := 14.0  # radians per second
## How long it takes to notice something new, at most.
const REACTION := 0.25
## How often it looks at what calls its attention, and not somewhere else.
const INTERESTED := 0.85
const INTERESTED_AHEAD := 0.2
## A blink: the lids come down, stay shut and go up slower.
const CLOSING := 0.07
const HELD := 0.05
const OPENING := 0.13
const BLINK_SECONDS := CLOSING + HELD + OPENING
const NEXT_BLINK := Vector2(1.0, 4.2)  # seconds from one to the next: least and most
const TWICE := 0.2  # how often it blinks two times in a row
const TWICE_GAP := 0.09
const SHUT := 0.12  # less open than this is shut
## How far the pupil goes from the middle of the eye, whose edge is 1.
const PUPIL_REACH := Vector2(0.4, 0.26)
## Seen from above, who looks at us looks a bit down.
const PUPIL_DOWN := 0.12

## 0 shut, 1 open.
var open := 1.0
## Where it looks from its body: radians to the right of the screen when it
## faces us, and -1 (down) to 1 (up).
var turn := 0.0
var lift := 0.0
var luck := RandomNumberGenerator.new()  # its own: each one goes its own way

var _blink := INF  # seconds since the last blink started
var _until_blink := 0.0
var _twice := false
var _until_dart := 0.0
var _darting := false
var _ahead := false
var _idle_look := Vector2.ZERO  # turn and lift when it looks at nothing
var _spot := Vector2.ZERO  # what calls its attention, from its feet
var _spot_lift := 0.0
var _watching := 0.0  # seconds left of that
var _interested := false


func _init() -> void:
	luck.randomize()
	_until_blink = luck.randf_range(0.0, NEXT_BLINK.y)
	_until_dart = luck.randf_range(0.3, 2.0)


## Something calls its attention for some [param seconds], at [param offset] from
## its feet on the ground (x right, y down the screen; any unit). Call it again
## while it lasts or when it moves. [param up]: from -1 (low) to 1 (high).
func watch(offset: Vector2, up := 0.0, seconds := 1.5) -> void:
	if offset.is_zero_approx():
		return
	if not is_watching() or absf(angle_difference(bearing(), atan2(offset.x, offset.y))) > 0.8:
		_until_dart = minf(_until_dart, luck.randf_range(0.05, REACTION))
	_spot = offset
	_spot_lift = clampf(up, -1.0, 1.0)
	_watching = seconds


func is_watching() -> bool:
	return _watching > 0.0


## Towards what it watches, like the yaw of a puppet: 0 towards us, PI / 2 right.
func bearing() -> float:
	return atan2(_spot.x, _spot.y)


func is_shut() -> bool:
	return open < SHUT


## Whether the eyes are changing now: they need more drawings a second.
func is_busy() -> bool:
	return _darting or _blink < BLINK_SECONDS


## [param yaw]: where the body looks. [param ahead]: it is busy with what is in
## front of it (it walks, it fights) and hardly looks at the rest.
func advance(delta: float, yaw: float, ahead: bool) -> void:
	_advance_blink(delta)
	_watching = maxf(0.0, _watching - delta)
	_until_dart -= delta
	if ahead != _ahead:
		_ahead = ahead
		_until_dart = minf(_until_dart, REACTION)
	if _until_dart <= 0.0:
		_choose()
	var now := Vector2(turn, lift)
	var next := now.move_toward(_goal(yaw), DART_SPEED * delta)
	_darting = now.distance_squared_to(next) > 0.0001
	turn = next.x
	lift = next.y


## Where the pupil is, from the middle of an eye whose edge is 1. It says where
## the eyes look also in profile, so it depends on the [param yaw] of the body.
func pupil(yaw: float) -> Vector2:
	var way := yaw + turn
	return Vector2(sin(way) * PUPIL_REACH.x, cos(way) * PUPIL_DOWN - lift * PUPIL_REACH.y)


func _goal(yaw: float) -> Vector2:
	if _interested and is_watching():
		var side := angle_difference(yaw, bearing())
		if absf(side) < BEHIND:
			return Vector2(clampf(side, -MOST_TURN, MOST_TURN), _spot_lift)
	return _idle_look


## The next thing to look at, and for how long.
func _choose() -> void:
	_interested = luck.randf() < (INTERESTED_AHEAD if _ahead else INTERESTED)
	var before := _idle_look
	if luck.randf() < (0.8 if _ahead else 0.35):
		_idle_look = Vector2(luck.randf_range(-0.12, 0.12), 0.0)
		_until_dart = luck.randf_range(0.9, 2.6)
	else:
		_idle_look = Vector2(luck.randf_range(0.4, 1.1) * (1.0 if luck.randf() < 0.5 else -1.0), luck.randf_range(-0.5, 0.7))
		_until_dart = luck.randf_range(0.3, 0.7) if _ahead else luck.randf_range(0.5, 2.0)
	if before.distance_to(_idle_look) > 0.8 and luck.randf() < 0.35:
		_until_blink = 0.0  # a blink often goes with a long look


func _advance_blink(delta: float) -> void:
	if _blink >= BLINK_SECONDS:
		_until_blink -= delta
		if _until_blink > 0.0:
			return
		_blink = 0.0
	_blink += delta
	if _blink < CLOSING:
		open = 1.0 - _blink / CLOSING
	elif _blink < CLOSING + HELD:
		open = 0.0
	else:
		open = minf(1.0, (_blink - CLOSING - HELD) / OPENING)
	if _blink >= BLINK_SECONDS:
		_twice = not _twice and luck.randf() < TWICE
		_until_blink = TWICE_GAP if _twice else luck.randf_range(NEXT_BLINK.x, NEXT_BLINK.y)
