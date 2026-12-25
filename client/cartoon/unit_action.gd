class_name UnitAction
extends RefCounted
## What a unit does besides walking: a blow, a spell, taking a hit or dying.
## It only keeps the time; the puppet turns it into a pose.

enum Kind { NONE, ATTACK, CAST, HURT, DEATH }

const ATTACK_SECONDS := 0.5
const CAST_SECONDS := 0.58
const HURT_SECONDS := 0.28
const FALL_SECONDS := 0.6
const FLASH_SECONDS := 0.22
const FLASH_COLOR := Color(1.0, 0.95, 0.9, 0.75)
## How long the arms take to go up when a spell starts, and to go down.
const CAST_RAISE := 0.18
## If the end of a spell never arrives, the arms go down this long after it was due.
const CAST_GRACE := 1.0

var kind := Kind.NONE
var _time := 0.0
var _hold := 0.0  # seconds left with the arms up, at most
var _flash := 0.0


func attack() -> void:
	_start(Kind.ATTACK)


## [param seconds]: how long the spell takes; 0 if it is instant.
func cast(seconds: float = 0.0) -> void:
	_start(Kind.CAST)
	_hold = seconds + CAST_GRACE if seconds > 0.0 and kind == Kind.CAST else 0.0


## The spell we were casting goes off.
func release() -> void:
	if is_holding():
		_hold = 0.0
		_time = CAST_RAISE


func is_holding() -> bool:
	return kind == Kind.CAST and _hold > 0.0


## Takes a hit: a flash, and it is squashed unless it was doing something.
func hurt() -> void:
	if kind == Kind.DEATH:
		return
	_flash = FLASH_SECONDS
	if kind == Kind.NONE or kind == Kind.HURT:
		_start(Kind.HURT)


## Falls and stays down. [param at_once]: it was already dead when we saw it.
func die(at_once: bool = false) -> void:
	if kind == Kind.DEATH:
		return
	_flash = 0.0
	_start(Kind.DEATH)
	if at_once:
		_time = 60.0


## Nothing special: standing or walking (also coming back to life).
func stop() -> void:
	kind = Kind.NONE


func advance(delta: float) -> void:
	_time += delta
	_flash = maxf(0.0, _flash - delta)
	if is_holding():
		_hold -= delta
		if _hold <= 0.0:
			stop()
	elif kind != Kind.DEATH and kind != Kind.NONE and _time >= _length():
		stop()


## From 0 to 1, how far it is into [param of]; -1 if it is doing something else.
func progress(of: Kind) -> float:
	return clampf(_time / _length(), 0.0, 1.0) if kind == of else -1.0


## 0 with the arms down, 1 up, while casting.
func cast_lift() -> float:
	if kind != Kind.CAST:
		return 0.0
	var up := clampf(_time / CAST_RAISE, 0.0, 1.0)
	return up if is_holding() or _time < CAST_RAISE else 1.0 - clampf((_time - CAST_RAISE) / (CAST_SECONDS - CAST_RAISE), 0.0, 1.0)


## Whether the picture still changes by itself.
func is_busy() -> bool:
	return _flash > 0.0 or (kind != Kind.NONE and not (kind == Kind.DEATH and _time > FALL_SECONDS))


## Colour of the hit; its alpha, how much of it.
func tint() -> Color:
	return Color(FLASH_COLOR, FLASH_COLOR.a * _flash / FLASH_SECONDS)


func _start(new_kind: Kind) -> void:
	if kind == Kind.DEATH:
		return
	kind = new_kind
	_time = 0.0
	_hold = 0.0


func _length() -> float:
	match kind:
		Kind.ATTACK: return ATTACK_SECONDS
		Kind.CAST: return CAST_SECONDS
		Kind.DEATH: return FALL_SECONDS
	return HURT_SECONDS
