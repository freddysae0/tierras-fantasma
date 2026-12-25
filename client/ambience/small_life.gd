class_name SmallLife
extends Node2D
## Small things that move and matter to nobody: fireflies on warm nights,
## birds that cross the sky by day, the dust that running raises. Nothing here
## comes from the server and nothing can be touched.

const FIREFLIES := 16
const FIREFLY := Color("d8f078")
const BIRD_EVERY := 40.0  # seconds, about
const BIRD_SPEED := 90.0
const DUST_SECONDS := 0.45
const MAX_DUST := 40

## How many fireflies (0 to 1) and which birds ("gull", "crow" or none).
var fireflies := 0.0
var birds := ""
## The middle of the screen, in pixels of the world, and its size.
var eye := Vector2.ZERO
var screen := Vector2(960, 540)
var light := Color.WHITE

var _flies: Array[Vector2] = []
var _flock: Array[Vector2] = []
var _flock_speed := Vector2.ZERO
var _until_birds := BIRD_EVERY * 0.4
var _dust: Array = []  # [position, age, colour]
var _time := 0.0
var _was_empty := false


func _init() -> void:
	name = "SmallLife"
	z_index = 40  # over the bodies, under the names (50)
	material = DayNight.unlit()  # fireflies shine; the rest is dimmed by hand


## A puff under the feet of someone who runs.
func raise_dust(at: Vector2, color: Color) -> void:
	if _dust.size() >= MAX_DUST:
		_dust.pop_front()
	_dust.append([at + Vector2(randf_range(-3, 3), randf_range(-1, 1)), 0.0, color])


func dust_count() -> int:
	return _dust.size()


func fly_count() -> int:
	return _flies.size()


func bird_count() -> int:
	return _flock.size()


func _process(delta: float) -> void:
	_time += delta
	_move_flies(delta)
	_move_birds(delta)
	for puff in _dust:
		puff[0] += Vector2(0, -9) * delta
		puff[1] += delta
	while not _dust.is_empty() and _dust[0][1] >= DUST_SECONDS:
		_dust.pop_front()
	var empty := _dust.is_empty() and _flies.is_empty() and _flock.is_empty()
	if not (empty and _was_empty):
		queue_redraw()
	_was_empty = empty


func _move_flies(delta: float) -> void:
	var wanted := roundi(FIREFLIES * fireflies)
	while _flies.size() > wanted:
		_flies.pop_back()
	while _flies.size() < wanted:
		_flies.append(eye + Vector2(randf() - 0.5, randf() - 0.5) * screen)
	for i in _flies.size():
		var p := _flies[i] + Vector2(sin(_time * 0.7 + i * 1.7), cos(_time * 0.9 + i * 2.3)) * 11.0 * delta
		# Those left behind come back in on the other side.
		var from_eye := p - eye + screen / 2.0
		_flies[i] = eye - screen / 2.0 + Vector2(fposmod(from_eye.x, screen.x), fposmod(from_eye.y, screen.y))


func _move_birds(delta: float) -> void:
	if _flock.is_empty():
		if birds == "":
			return
		_until_birds -= delta
		if _until_birds > 0.0:
			return
		_until_birds = BIRD_EVERY * randf_range(0.6, 1.8)
		var side := 1.0 if randf() < 0.5 else -1.0
		_flock_speed = Vector2(side, randf_range(-0.35, 0.35)) * BIRD_SPEED
		var start := eye + Vector2(-side * (screen.x / 2.0 + 30.0), randf_range(-0.35, 0.35) * screen.y)
		for i in randi_range(1, 5):
			_flock.append(start + Vector2(-side * 14.0 * i, (9.0 if i % 2 == 0 else -9.0) * ceilf(i / 2.0)))
		return
	for i in _flock.size():
		_flock[i] += _flock_speed * delta
	if absf(_flock[0].x - eye.x) > screen.x and absf(_flock.back().x - eye.x) > screen.x:
		_flock.clear()


func _draw() -> void:
	for puff in _dust:
		var age: float = puff[1] / DUST_SECONDS
		var c: Color = puff[2] * light
		c.a = 0.55 * (1.0 - age)
		var size := 2.0 + roundf(age * 3.0)
		draw_rect(Rect2((puff[0] as Vector2).round() - Vector2.ONE * size / 2.0, Vector2.ONE * size), c)
	for i in _flies.size():
		var glow := maxf(0.0, sin(_time * 1.6 + i * 2.1))
		if glow > 0.05:
			var p := _flies[i].round()
			draw_rect(Rect2(p - Vector2(1, 1), Vector2(3, 3)), Color(FIREFLY, 0.28 * glow))
			draw_rect(Rect2(p, Vector2.ONE), Color(FIREFLY, glow))
	var body := (Color("f2f2ee") if birds == "gull" else Color("2a2630")) * light
	body.a = 1.0
	for i in _flock.size():
		var p := _flock[i].round()
		var wing := roundf(sin(_time * 9.0 + i) * 3.0)
		draw_line(p, p + Vector2(-5, -wing), body, 1.0)
		draw_line(p, p + Vector2(5, -wing), body, 1.0)
		draw_rect(Rect2(p - Vector2(1, 0), Vector2(3, 1)), body)
