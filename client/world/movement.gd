class_name Movement
extends RefCounted
## The movement rule, written once in GDScript and once in C++ (server). The
## client uses it to predict its own character; the server, to decide.
## Shared test cases make sure both give the same result (cliente.md, "En el
## mundo"). Positions are in tiles (floats); speed in tiles per second.
##
## One step: move in one of 8 directions at a fixed speed (diagonals
## normalised), axis by axis, so the character slides along walls instead of
## stopping dead. A position is free if the tile under each of the four
## points of the feet box is walkable.

## direction -> unit vector. 0 = still; 1-8 = N, NE, E, SE, S, SW, W, NW (y grows down).
const DIRECTIONS := [
	Vector2.ZERO, Vector2(0, -1), Vector2(0.70710678, -0.70710678), Vector2(1, 0), Vector2(0.70710678, 0.70710678),
	Vector2(0, 1), Vector2(-0.70710678, 0.70710678), Vector2(-1, 0), Vector2(-0.70710678, -0.70710678),
]
## Half size of the feet box, in tiles.
const FEET_HALF_WIDTH := 0.3
const FEET_HALF_HEIGHT := 0.15
## Fixed simulation step (the server tick): 50 ms.
const TICK_SECONDS := 0.05
## Rules v2 (proposed to the server, 21): running (Shift) multiplies the speed;
## in water the speed is halved and there is no running. A tile is water when
## its four corners are "swim" terrains (shared/data/terrain.json). The client
## only uses them when the protocol has the "flags" field in CMSG_MOVE_INPUT,
## i.e. when the server applies the same rule.
const RUN_FACTOR := 1.6
const SWIM_FACTOR := 0.5
const FLAG_RUN := 1


## Returns the new position after one tick. [param is_walkable] answers
## func(tile_x: int, tile_y: int) -> bool.
## [param flags]: FLAG_RUN. [param is_water]: func(tile_x, tile_y) -> bool
## (rules v2; leave it empty for v1).
static func step(position: Vector2, direction: int, speed: float, is_walkable: Callable, dt: float = TICK_SECONDS,
		flags: int = 0, is_water: Callable = Callable()) -> Vector2:
	if direction <= 0 or direction >= DIRECTIONS.size():
		return position
	var effective := speed_for(position, speed, flags, is_water)
	var delta: Vector2 = DIRECTIONS[direction] * effective * dt
	var result := position
	var try_x := Vector2(result.x + delta.x, result.y)
	if is_free(try_x, is_walkable):
		result = try_x
	var try_y := Vector2(result.x, result.y + delta.y)
	if is_free(try_y, is_walkable):
		result = try_y
	return result


## The speed for this tick: halved in water (no running there), × RUN_FACTOR running.
static func speed_for(position: Vector2, speed: float, flags: int, is_water: Callable) -> float:
	if is_water.is_valid() and is_water.call(floori(position.x), floori(position.y)):
		return speed * SWIM_FACTOR
	if flags & FLAG_RUN:
		return speed * RUN_FACTOR
	return speed


## Whether the protocol (and so the server) already has rules v2.
static func rules_v2() -> bool:
	return Opcodes.FIELDS[Opcodes.CMSG_MOVE_INPUT].any(func(f: Array) -> bool: return f[0] == "flags")


static func is_free(position: Vector2, is_walkable: Callable) -> bool:
	for offset in [Vector2(-FEET_HALF_WIDTH, -FEET_HALF_HEIGHT), Vector2(FEET_HALF_WIDTH, -FEET_HALF_HEIGHT),
			Vector2(-FEET_HALF_WIDTH, FEET_HALF_HEIGHT), Vector2(FEET_HALF_WIDTH, FEET_HALF_HEIGHT)]:
		var p: Vector2 = position + offset
		if not is_walkable.call(floori(p.x), floori(p.y)):
			return false
	return true


## Direction (0-8) from an input vector (keyboard or path), for CMSG_MOVE_INPUT.
static func direction_from_vector(v: Vector2) -> int:
	if v.length_squared() < 0.01:
		return 0
	var angle := fposmod(atan2(v.x, -v.y), TAU)  # 0 = north, clockwise
	return int(roundf(angle / (TAU / 8.0))) % 8 + 1


## Facing (0 down, 1 left, 2 right, 3 up) that best shows a direction with the
## four LPC animation rows.
static func facing_for(direction: int, current: int) -> int:
	match direction:
		1: return 3
		5: return 0
		3, 2, 4: return 2
		7, 6, 8: return 1
	return current
