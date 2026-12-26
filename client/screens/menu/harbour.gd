class_name Harbour
extends Control
## Behind the screens before the world: San Borondón at dusk, a ship that
## comes to port and, under the water, the eye of what the island really is.
## The picture is drawn by tools/art/gen_harbour.py and covers the window.

const SIZE := Vector2(960, 540)  # of the drawing, in pixels of the base
const TEAR := Vector2(508, 118)
const SHIP := Vector2(150, 452)  # its waterline
const SHIP_SIZE := Vector2(196, 162)
const SHIP_KEEL := Vector2(85, 152)
const EYE := Vector2(543, 429)
const EYE_SIZE := Vector2(19, 8.5)
const GULLS: PackedVector2Array = [Vector2(618, 235), Vector2(210, 208), Vector2(584, 200)]
const RIPPLES := 26

## Where it looks, in the coordinates of the screen; INF: straight ahead.
var look_at_point := Vector2.INF
## It shuts its eye: somebody is writing a password.
var asleep := false
## From 0 to 1: how dark it is, so that what is in front can be read.
var dimmed := 0.0
var _open := 1.0
var _alarm := 0.0
var _time := 0.0
var _picture: Texture2D = load("res://assets/ui/menu/harbour.svg")
var _ship: Texture2D = load("res://assets/ui/menu/ship.svg")
var _glow := GradientTexture2D.new()


func _init() -> void:
	name = "Harbour"
	mouse_filter = Control.MOUSE_FILTER_IGNORE
	clip_contents = true
	texture_filter = CanvasItem.TEXTURE_FILTER_LINEAR_WITH_MIPMAPS
	var fade := Gradient.new()
	fade.colors = PackedColorArray([Color.WHITE, Color(1, 1, 1, 0)])
	_glow.gradient = fade
	_glow.fill = GradientTexture2D.FILL_RADIAL
	_glow.fill_from = Vector2(0.5, 0.5)
	_glow.fill_to = Vector2(1.0, 0.5)


## Something was wrong: the eye opens wide and lights up for a moment.
func startle() -> void:
	_alarm = 1.0


func _process(delta: float) -> void:
	_time += delta
	_alarm = move_toward(_alarm, 0.0, delta * 0.7)
	_open = move_toward(_open, 0.0 if asleep else 1.0, delta * 5.0)
	queue_redraw()


func _draw() -> void:
	var zoom := maxf(size.x / SIZE.x, size.y / SIZE.y)
	draw_set_transform((size - SIZE * zoom) / 2.0, 0.0, Vector2.ONE * zoom)
	draw_texture_rect(_picture, Rect2(Vector2.ZERO, SIZE), false)
	_light(TEAR, Vector2(190, 170), UiTheme.color("menu_tear"), 0.10 + 0.08 * sin(_time * 1.3))
	for i in RIPPLES:  # the light on the water, that never stays still
		var far := fposmod(i * 0.618, 1.0)
		var at := Vector2(fposmod(i * 137.5 + _time * (4.0 + 9.0 * far), SIZE.x + 80.0) - 40.0, 362.0 + far * far * 170.0)
		var wide := 9.0 + far * 26.0
		draw_line(at - Vector2(wide, 0), at + Vector2(wide, 0), Color(UiTheme.color("menu_ripple"), 0.22 * sin(PI * fposmod(_time * 0.23 + i * 0.37, 1.0))), 1.0 + far, true)
	_draw_eye()
	for i in GULLS.size():
		var at := GULLS[i] + Vector2(sin(_time * 0.21 + i * 2.0) * 34.0, sin(_time * 0.5 + i) * 7.0)
		var flap := 3.0 + 2.5 * sin(_time * 3.0 + i * 2.0)
		draw_polyline([at + Vector2(-8, -flap), at + Vector2(-3, -flap * 1.1 - 1.0), at, at + Vector2(3, -flap * 1.1 - 1.0), at + Vector2(8, -flap)], UiTheme.color("ink"), 1.6, true)
	var sway := sin(_time * 0.9)
	var base := Transform2D(0.0, Vector2.ONE * zoom, 0.0, (size - SIZE * zoom) / 2.0)
	_light(SHIP + Vector2(0, 4), Vector2(118, 14), UiTheme.color("ink"), 0.7)
	draw_set_transform_matrix(base * Transform2D(sway * 0.022, SHIP + Vector2(sin(_time * 0.13) * 9.0, sin(_time * 1.25) * 1.8)))
	draw_texture_rect(_ship, Rect2(-SHIP_KEEL, SHIP_SIZE), false)
	draw_set_transform(Vector2.ZERO)
	if dimmed > 0.0:
		draw_rect(Rect2(Vector2.ZERO, size), Color(UiTheme.color("ink"), dimmed))


func _light(at: Vector2, radii: Vector2, color: Color, strength: float) -> void:
	draw_texture_rect(_glow, Rect2(at - radii, radii * 2.0), false, Color(color, strength))


func _draw_eye() -> void:
	var blink := 0.1 if fmod(_time, 7.3) < 0.16 else 1.0
	var open := maxf(_open * blink, _alarm)
	_light(EYE, Vector2(58, 30) * (1.0 + _alarm * 0.6), UiTheme.color("menu_eye"), (0.34 + 0.4 * _alarm) * open)
	var wide := EYE_SIZE.x
	var tall := EYE_SIZE.y * open * (1.0 + _alarm * 0.5)
	if open < 0.12:
		draw_arc(EYE + Vector2(0, -12), 22.0, PI * 0.32, PI * 0.68, 16, Color(UiTheme.color("menu_eye"), 0.5), 1.6, true)
		return
	var edge := PackedVector2Array()
	for i in 13:
		edge.append(EYE + Vector2(lerpf(-wide, wide, i / 12.0), -sin(PI * i / 12.0) * tall))
	for i in range(1, 12):
		edge.append(EYE + Vector2(lerpf(wide, -wide, i / 12.0), sin(PI * i / 12.0) * tall * 0.75))
	draw_colored_polygon(edge, UiTheme.color("menu_eye"))
	edge.append(edge[0])
	draw_polyline(edge, UiTheme.color("menu_deep"), 2.4, true)
	var zoom := maxf(size.x / SIZE.x, size.y / SIZE.y)
	var aim := Vector2.ZERO if look_at_point == Vector2.INF else ((get_global_transform().affine_inverse() * look_at_point - (size - SIZE * zoom) / 2.0) / zoom - EYE) / 40.0
	var pupil := EYE + aim.limit_length(1.0) * Vector2(7.0, 1.2)
	var thin := lerpf(1.7, 3.2, _alarm)
	draw_colored_polygon([pupil + Vector2(0, -tall * 0.78), pupil + Vector2(thin, 0), pupil + Vector2(0, tall * 0.6), pupil + Vector2(-thin, 0)], UiTheme.color("menu_deep"))
