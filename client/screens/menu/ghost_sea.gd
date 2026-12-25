class_name GhostSea
extends Control
## Behind the screens before the world: the Atlantic at sunset, with islands
## on the horizon that are there and then are not, as in the old maps.
## What is added with [method add_afloat] floats behind the nearest waves.

const MIDDLE := 480.0  # of the drawing, which is in pixels of the base
const BANDS := ["dusk_high", "dusk_middle", "dusk_low", "dusk_edge"]
const SUN := Vector2(560, 0)  # from the horizon
## Ghost islands: middle and size, from the horizon, and how long they stay.
const GHOSTS := [[Vector2(120, 0), Vector2(150, 34), 13.0], [Vector2(760, 0), Vector2(190, 46), 17.0], [Vector2(420, 0), Vector2(90, 22), 11.0]]
const CLOUDS: PackedVector2Array = [Vector2(230, 24), Vector2(640, 92), Vector2(890, 36), Vector2(30, 150)]
const WAVE := 46.0  # pixels from one crest to the next

## Height of the horizon and of the nearest waves, from the middle of the screen.
var horizon := 40.0
var shore := 130.0
var _time := 0.0
var _afloat := Node2D.new()
var _front := Control.new()


func _init() -> void:
	name = "Sea"
	mouse_filter = Control.MOUSE_FILTER_IGNORE
	add_child(_afloat)
	_front.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_front.draw.connect(_draw_front)
	add_child(UiKit.full_rect(_front))


## [param at]: from the top left corner of the sheet of the base size.
func add_afloat(node: Node2D, at: Vector2) -> void:
	node.position = at - Vector2(MIDDLE, 270)
	_afloat.add_child(node)


func _process(delta: float) -> void:
	_time += delta
	_afloat.position = (size / 2.0).round()
	queue_redraw()
	_front.queue_redraw()


func _draw() -> void:
	var line := roundf(size.y / 2.0 + horizon)
	var left := roundf(size.x / 2.0 - MIDDLE)
	for i in BANDS.size():
		var top := line * i / float(BANDS.size())
		draw_rect(Rect2(0, top, size.x, line - top + 1.0), UiTheme.color(BANDS[i]))
	for i in CLOUDS.size():
		_cloud(CLOUDS[i] + Vector2(left + sin(_time * 0.07 + i * 2.0) * 30.0, 0), 0.8 + 0.25 * (i % 3))
	draw_circle(SUN + Vector2(left, line), 58.0, UiTheme.color("dusk_sun"), true, -1.0, true)
	for ghost in GHOSTS:
		var there := clampf(sin(_time / ghost[2] * TAU + ghost[1].x) * 1.6 + 0.6, 0.0, 1.0)
		_ghost(ghost[0] + Vector2(left, line), ghost[1], there)
	draw_rect(Rect2(0, line, size.x, size.y - line), UiTheme.color("sea_far"))
	draw_line(Vector2(0, line), Vector2(size.x, line), UiTheme.color("ink"), 2.0)
	for i in 4:  # the sun on the water
		var wide := 62.0 - i * 13.0 + sin(_time * 1.7 + i) * 6.0
		draw_line(SUN + Vector2(left - wide, line + 9.0 + i * 9.0), SUN + Vector2(left + wide, line + 9.0 + i * 9.0), UiTheme.color("dusk_sun"), 3.0, true)
	_waves(self, lerpf(line, size.y / 2.0 + shore, 0.45), "sea_middle", 0.35, 5.0)


func _draw_front() -> void:
	var near := size.y / 2.0 + shore
	_waves(_front, near, "sea_near", -0.5, 7.0)
	_waves(_front, near + 46.0, "sea_front", 0.7, 9.0)


## A row of waves from [param top] down to the bottom of the screen.
func _waves(canvas: CanvasItem, top: float, token: String, speed: float, height: float) -> void:
	var edge := PackedVector2Array()
	var shift := fposmod(_time * speed * 20.0, WAVE)
	var bob := sin(_time * 1.2 + top) * 2.0
	var x := -WAVE + shift
	while x <= size.x + WAVE:
		for i in 8:
			edge.append(Vector2(x + WAVE * i / 8.0, top + bob - absf(sin(PI * i / 8.0)) * -height))
		x += WAVE
	var water := edge.duplicate()
	water.append(Vector2(size.x + WAVE * 2.0, size.y + 20.0))
	water.append(Vector2(-WAVE, size.y + 20.0))
	canvas.draw_colored_polygon(water, UiTheme.color(token))
	canvas.draw_polyline(edge, UiTheme.color("ink"), 3.0, true)
	for i in edge.size():
		edge[i].y += 6.0
	canvas.draw_polyline(edge, Color(UiTheme.color("sea_foam"), 0.55), 2.0, true)


func _ghost(at: Vector2, extent: Vector2, there: float) -> void:
	if there <= 0.0:
		return
	var land := PackedVector2Array([at + Vector2(-extent.x / 2.0, 1)])
	for i in 13:
		var part := i / 12.0
		land.append(at + Vector2((part - 0.5) * extent.x, -extent.y * sin(part * PI) * (0.7 + 0.3 * sin(part * 11.0 + extent.x)) - 1.0))
	land.append(at + Vector2(extent.x / 2.0, 1))
	draw_colored_polygon(land, Color(UiTheme.color("dusk_ghost"), 0.75 * there))


func _cloud(at: Vector2, zoom: float) -> void:
	for part in [Vector3(-26, 0, 13), Vector3(-6, -7, 18), Vector3(18, -2, 15), Vector3(36, 3, 9)]:
		draw_circle(at + Vector2(part.x, part.y) * zoom, part.z * zoom, UiTheme.color("dusk_cloud"), true, -1.0, true)
	draw_rect(Rect2(at + Vector2(-26, 0) * zoom, Vector2(62, 13) * zoom), UiTheme.color("dusk_cloud"))
