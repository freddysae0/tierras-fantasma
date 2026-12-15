class_name LpcAction
extends RefCounted
## What an LPC character does besides walking: a blow, a spell, taking a hit
## or dying, with the rows its sheets already have. It only says which cell to
## draw; LpcCharacter draws it.

enum Kind { NONE, ATTACK, CAST, HURT, DEATH }

const FPS := 12.0
const HURT_SECONDS := 0.25
const FLASH_SECONDS := 0.3
## Darker, with no colour of its own: a red one turns light clothes into skin,
## and a white one wipes their folds out.
const FLASH_COLOR := Color(0.5, 0.5, 0.5)
## Casting keeps the arms up, between these two columns, until the spell goes.
const CAST_UP := 4
const CAST_SWAY_FPS := 4.0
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
	if kind == Kind.CAST and _hold > 0.0:
		_hold = 0.0
		_time = (CAST_UP + 1) / FPS


func is_holding() -> bool:
	return kind == Kind.CAST and _hold > 0.0


## Takes a hit: a flash, and it bends unless it was doing something.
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


## The cell of the sheet to draw, or (-1, -1) to stand or walk as usual.
func cell(facing: int, moving: bool) -> Vector2i:
	if kind == Kind.DEATH:
		return Vector2i(mini(int(_time * FPS), _columns("hurt") - 1), LpcCharacter.ANIMATIONS["hurt"][0])
	if kind == Kind.NONE or moving:
		return Vector2i(-1, -1)  # the legs come first: they would slide
	match kind:
		Kind.ATTACK:
			return Vector2i(mini(int(_time * FPS), _columns("slash") - 1), LpcCharacter.sheet_row("slash", facing))
		Kind.CAST:
			var column := int(_time * FPS)
			if _hold > 0.0 and column >= CAST_UP:
				column = CAST_UP + int(_time * CAST_SWAY_FPS) % 2
			return Vector2i(mini(column, _columns("cast") - 1), LpcCharacter.sheet_row("cast", facing))
	# The sheets only have the hurt row facing us: in the other directions, the
	# bent knees of the start of the blow, so a hit never turns anyone around.
	return Vector2i(1, LpcCharacter.ANIMATIONS["hurt"][0] if facing == 0 else LpcCharacter.sheet_row("slash", facing))


## Colour of the hit, white the rest of the time.
func tint() -> Color:
	return Color.WHITE.lerp(FLASH_COLOR, _flash / FLASH_SECONDS)


func _start(new_kind: Kind) -> void:
	if kind == Kind.DEATH:
		return
	kind = new_kind
	_time = 0.0
	_hold = 0.0


func _length() -> float:
	match kind:
		Kind.ATTACK: return _columns("slash") / FPS
		Kind.CAST: return _columns("cast") / FPS
	return HURT_SECONDS


static func _columns(animation: String) -> int:
	return LpcCharacter.ANIMATIONS[animation][1]
