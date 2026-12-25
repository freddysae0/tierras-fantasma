class_name Ink
extends RefCounted
## The hand that draws the interface: the same thick ink outline, flat colour
## and one hard shade as the puppets of the world (docs/arte/guia-de-arte.md).
## Measures are pixels of the base resolution; colours come from the tokens.

const LASHES := 4
const LID_POINTS := 14
## How much of the slot each eyelid covers when it is fully closed.
const UPPER_LID := 0.58
const LOWER_LID := 0.40

static var _styles := {}


## A drawing of assets/ui/hud, or null without art.
static func art(art_name: String) -> Texture2D:
	var path := "res://assets/ui/hud/%s.svg" % art_name
	return load(path) if ResourceLoader.exists(path) else null


## A rounded box, kept from one frame to the next.
static func style(fill: Color, radius: float, border := 0, top := true, bottom := true) -> StyleBoxFlat:
	var key := [fill, radius, border, top, bottom]
	if not _styles.has(key):
		var s := StyleBoxFlat.new()
		s.bg_color = fill
		s.draw_center = fill.a > 0.0
		s.border_color = UiTheme.color("ink")
		s.set_border_width_all(border)
		s.corner_radius_top_left = int(radius) if top else 0
		s.corner_radius_top_right = int(radius) if top else 0
		s.corner_radius_bottom_left = int(radius) if bottom else 0
		s.corner_radius_bottom_right = int(radius) if bottom else 0
		s.corner_detail = 10
		_styles[key] = s
	return _styles[key]


## A box with its outline and the hard shadow it drops.
static func box(canvas: CanvasItem, rect: Rect2, fill: Color, radius: float, drop := 3.0) -> void:
	if drop > 0.0:
		canvas.draw_style_box(style(UiTheme.color("ink"), radius), Rect2(rect.position + Vector2(0, drop), rect.size))
	canvas.draw_style_box(style(fill, radius, UiTheme.size("ink")), rect)


## A round bar that fills up, with its gloss and its shade.
static func bar(canvas: CanvasItem, rect: Rect2, ratio: float, fill: Color, back: Color) -> void:
	var radius := rect.size.y / 2.0
	canvas.draw_style_box(style(UiTheme.color("ink"), radius), Rect2(rect.position + Vector2(0, 2), rect.size))
	canvas.draw_style_box(style(back, radius), rect)
	var full := rect.grow(-1.0)
	var width := full.size.x * clampf(ratio, 0.0, 1.0)
	if width >= 1.0:
		canvas.draw_style_box(style(fill, radius), Rect2(full.position, Vector2(width, full.size.y)))
		var shade := Color(UiTheme.color("ink"), 0.24)
		var low := roundf(full.size.y * 0.4)
		canvas.draw_style_box(style(shade, low, 0, false), Rect2(full.position.x, full.end.y - low, width, low))
		if width > radius * 2.0:
			canvas.draw_line(full.position + Vector2(radius * 0.8, full.size.y * 0.26),
				full.position + Vector2(width - radius * 0.8, full.size.y * 0.26), Color(1, 1, 1, 0.45), full.size.y * 0.13, true)
	canvas.draw_style_box(style(Color.TRANSPARENT, radius, UiTheme.size("ink")), rect)


## A shape with its outline.
static func shape(canvas: CanvasItem, points: PackedVector2Array, fill: Color, line := 2.0) -> void:
	canvas.draw_colored_polygon(points, fill)
	var around := points.duplicate()
	around.append_array([points[0], points[1]])
	canvas.draw_polyline(around, UiTheme.color("ink"), line, true)


static func ring(canvas: CanvasItem, center: Vector2, radius: float, from: float, to: float, color: Color, line: float) -> void:
	canvas.draw_arc(center, radius, from, to, 40, color, line, true)


## The seal with the level.
static func star(canvas: CanvasItem, center: Vector2, radius: float, fill: Color) -> void:
	var points := PackedVector2Array()
	for i in 24:
		var away := radius if i % 2 == 0 else radius * 0.8
		points.append(center + Vector2.from_angle(TAU * i / 24.0) * away)
	shape(canvas, points, fill)


## A text with a thick outline, centred on [param center].
static func text(canvas: CanvasItem, font: Font, center: Vector2, words: String, font_size: int, color := Color.WHITE) -> void:
	var width := font.get_string_size(words, HORIZONTAL_ALIGNMENT_LEFT, -1, font_size).x
	var at := center + Vector2(-width / 2.0, (font.get_ascent(font_size) - font.get_descent(font_size)) / 2.0)
	canvas.draw_string_outline(font, at, words, HORIZONTAL_ALIGNMENT_LEFT, -1, font_size, UiTheme.size("text_outline"), UiTheme.color("ink"))
	canvas.draw_string(font, at, words, HORIZONTAL_ALIGNMENT_LEFT, -1, font_size, color)


## How closed the eye of a slot is, from what is left of its rest (0 to 1): it
## is never less than a quarter closed, so a glance tells it is not ready.
static func lid_closed(left_ratio: float) -> float:
	return 0.25 + 0.75 * clampf(left_ratio, 0.0, 1.0) if left_ratio > 0.0 else 0.0


## The two eyelids over a slot; [param closed] from 0 (awake) to 1 (asleep).
static func eyelids(canvas: CanvasItem, rect: Rect2, closed: float, corner: float) -> void:
	if closed <= 0.0:
		return
	var eye := _rounded(rect, corner)
	_lid(canvas, eye, rect, rect.end.y - rect.size.y * LOWER_LID * closed, -1.0, "lid_lower")
	var edge := _lid(canvas, eye, rect, rect.position.y + rect.size.y * UPPER_LID * closed, 1.0, "lid_upper")
	for i in LASHES:
		var at := edge[roundi(lerpf(0.24, 0.76, i / (LASHES - 1.0)) * (LID_POINTS - 1))]
		canvas.draw_line(at, at + Vector2((at.x - rect.get_center().x) * 0.2, 4.0), UiTheme.color("ink"), 2.0, true)


## One eyelid, down (or up) to [param middle]; returns the edge that moves,
## which is curved and only as wide as the eye.
static func _lid(canvas: CanvasItem, eye: PackedVector2Array, rect: Rect2, middle: float, way: float, token: String) -> PackedVector2Array:
	var bend := rect.size.y * 0.16 * way
	var edge := PackedVector2Array()
	for i in LID_POINTS:
		var part := i / (LID_POINTS - 1.0)
		edge.append(Vector2(lerpf(rect.end.x, rect.position.x, part), middle - bend * pow(part * 2.0 - 1.0, 2.0)))
	var out := (rect.position.y if way > 0.0 else rect.end.y) - way * rect.size.y
	var cover := edge.duplicate()
	cover.append(Vector2(rect.position.x, out))
	cover.append(Vector2(rect.end.x, out))
	for piece in Geometry2D.intersect_polygons(eye, cover):
		canvas.draw_colored_polygon(piece, UiTheme.color(token))
	for line in Geometry2D.intersect_polyline_with_polygon(edge, eye):
		canvas.draw_polyline(line, UiTheme.color("ink"), 2.0, true)
	return edge


static func _rounded(rect: Rect2, corner: float) -> PackedVector2Array:
	var points := PackedVector2Array()
	var inner := rect.grow(-corner)
	for quarter in 4:
		var center := Vector2(inner.end.x if quarter in [0, 3] else inner.position.x, inner.end.y if quarter < 2 else inner.position.y)
		for i in 5:
			points.append(center + Vector2.from_angle(PI / 2.0 * (quarter + i / 4.0)) * corner)
	return points
