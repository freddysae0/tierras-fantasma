class_name PropShapes
extends RefCounted
## The shapes that props are made of. A prop is a list of parts, each one
## [shape, x, y, {options}]: the name of a function of this script, where it goes
## (pixels from the foot of the prop, y up) and what makes it different. They
## are drawn in order, the last one in front.
##
## Options that any part admits: "join" (it shares the outline of the part
## before it) and "line" (how thick its outline is; small things need less).
## A colour is a name of "paint" in props_cartoon.json or a number ("ff8800").

const SHADE := Color(0.82, 0.74, 0.83)  # the one of puppet.gdshader
## Of a flag: how many radians fit in its width, and how many go by in a second.
const WAVES := 5.5
const WAVE_SPEED := 4.5

var pen: PuppetPen
var paint := {}
## Seconds: what moves depends only on it.
var clock := 0.0


func draw(to: PuppetPen, parts: Array, colours: Dictionary, now: float) -> void:
	pen = to
	paint = colours
	clock = now
	var usual := pen.line
	for part: Array in parts:
		var options: Dictionary = part[3] if part.size() > 3 else {}
		if not options.get("join", false):
			_next()
		pen.line = options.get("line", usual)
		call(part[0], Vector2(part[1], part[2]), options)
	pen.line = usual


# --- Helpers ----------------------------------------------------------------

## What comes now goes in front, with its own outline.
func _next() -> void:
	pen.group(Vector3.ZERO)


func _color(options: Dictionary, field: String, usual: String) -> Color:
	var wanted: String = options.get(field, usual)
	return paint[wanted] if paint.has(wanted) else Color(wanted)


## The same colour with the light on it.
static func _lit(color: Color) -> Color:
	return Color.from_hsv(color.h, color.s * 0.78, minf(color.v * 1.24, 1.0), color.a)


static func _v(at: Vector2) -> Vector3:
	return Vector3(at.x, at.y, 0.0)


static func _pair(numbers: Array) -> Vector2:
	return Vector2(numbers[0], numbers[1])


## [param foot]: the middle of its lower side.
func _rect(foot: Vector2, wide: float, tall: float, corner: float, color: Color, outlined := false) -> void:
	var left := foot - Vector2(wide / 2.0, 0)
	pen.slab(_v(left), _v(left + Vector2(0, tall)), _v(left + Vector2(wide, tall)), corner, color, outlined)


func _oval(at: Vector2, radii: Vector2, color: Color, outlined := false, shaded := false, turn := 0.0) -> void:
	pen.ellipse(Vector2(at.x, -at.y), radii, color, -turn, shaded, outlined)


func _stroke(from: Vector2, bend: Vector2, to: Vector2, start: float, end: float, color: Color, solid := false) -> void:
	pen.limb(_v(from), _v(bend), _v(to), start, end, color, solid, solid)


func _straight(from: Vector2, to: Vector2, width: float, color: Color, solid := false) -> void:
	_stroke(from, (from + to) / 2.0, to, width, width, color, solid)


# --- Simple shapes ----------------------------------------------------------

## A thick stroke with round ends: a post, a rope, a rib. "to" and "bend" are
## measured from where it starts, "bend" from its middle.
func beam(at: Vector2, o: Dictionary) -> void:
	var to := at + _pair(o["to"])
	var width: float = o.get("width", 2.5)
	var middle := (at + to) / 2.0 + _pair(o.get("bend", [0, 0])) * 2.0
	_stroke(at, middle, to, width, o.get("end", width), _color(o, "color", "wood"), true)


## A thin line over what there is.
func mark(at: Vector2, o: Dictionary) -> void:
	var to := at + _pair(o["to"])
	var width: float = o.get("width", 0.8)
	var middle := (at + to) / 2.0 + _pair(o.get("bend", [0, 0])) * 2.0
	_stroke(at, middle, to, width, o.get("end", width), _color(o, "color", "wood_dark"))


## A flat board, turned by "turn" (radians). [param at]: its centre.
func board(at: Vector2, o: Dictionary) -> void:
	var along := Vector2.from_angle(o.get("turn", 0.0)) * float(o["wide"]) / 2.0
	var up := along.orthogonal().normalized() * -float(o["tall"]) / 2.0
	pen.slab(_v(at - along - up), _v(at - along + up), _v(at + along + up), o.get("corner", 1.5), _color(o, "color", "wood"), not o.get("flat", false))


func disc(at: Vector2, o: Dictionary) -> void:
	_oval(at, Vector2(o["wide"], o["tall"]), _color(o, "color", "stone"), not o.get("flat", false), false, o.get("turn", 0.0))


func ball(at: Vector2, o: Dictionary) -> void:
	_oval(at, Vector2(o["wide"], o["tall"]), _color(o, "color", "stone"), true, true, o.get("turn", 0.0))


func shine(at: Vector2, o: Dictionary) -> void:
	pen.glow(Vector2(at.x, -at.y), Vector2(o["wide"], o["tall"]), Color(_color(o, "color", "fire"), o.get("alpha", 0.3)))


## A block with its front and its top, lit. "bricks": rows of them; "planks":
## how many boards it is made of.
func box(at: Vector2, o: Dictionary) -> void:
	var wide: float = o["wide"]
	var tall: float = o["tall"]
	var corner: float = o.get("corner", 2.0)
	var color := _color(o, "color", "wood")
	_rect(at, wide, tall + float(o.get("deep", 0.0)), corner, _lit(color), true)
	_rect(at, wide, tall, corner, color)
	var dark := clampf(wide * 0.12, 1.5, 6.0)
	_rect(at + Vector2((wide - dark) / 2.0, 0), dark, tall, 1.0, color * SHADE)
	var line := color.darkened(0.28)
	var rows: int = o.get("bricks", 0)
	for row in rows:
		var y := at.y + tall * row / rows
		if row > 0:
			_straight(Vector2(at.x - wide / 2.0 + 1.5, y), Vector2(at.x + wide / 2.0 - 1.5, y), 0.5, line)
		for n in range(1, 4):
			var x := at.x + wide * (n / 4.0 - 0.5 + (0.12 if row % 2 == 0 else -0.05))
			_straight(Vector2(x, y + 1), Vector2(x, y + tall / rows - 1), 0.5, line)
	var planks: int = o.get("planks", 0)
	for n in range(1, planks):
		var x := at.x + wide * (n / float(planks) - 0.5)
		_straight(Vector2(x, at.y + 1.5), Vector2(x, at.y + tall - 1.5), 0.5, line)


# --- Containers -------------------------------------------------------------

func barrel(at: Vector2, _o: Dictionary) -> void:
	var wood: Color = paint["wood"]
	_rect(at, 21, 29, 3, wood, true)
	pen.ball(_v(at + Vector2(0, 14)), Vector3(13, 13.5, 1), wood)
	for x: float in [-5, 4]:
		_stroke(at + Vector2(x, 2), at + Vector2(x * 1.7, 14), at + Vector2(x, 25), 0.5, 0.5, wood.darkened(0.28))
	for y: float in [6.5, 19.5]:
		_stroke(at + Vector2(-11.4, y), at + Vector2(0, y - 4.5), at + Vector2(11.4, y), 1.5, 1.5, paint["iron"])
	_oval(at + Vector2(0, 28), Vector2(10.5, 4.2), paint["wood_light"], true)
	_oval(at + Vector2(0, 28), Vector2(7.6, 2.5), wood)


## "cross": two boards across its front instead of one.
func crate(at: Vector2, o: Dictionary) -> void:
	var wide: float = o["wide"]
	var tall: float = o["tall"]
	box(at, {"wide": wide, "tall": tall, "deep": o["deep"], "color": "wood_light"})
	_rect(at + Vector2(0, 3.5), wide - 7, tall - 7, 1, paint["wood_dark"])
	var half := Vector2(wide / 2.0 - 4.0, tall / 2.0 - 4.0)
	var middle := at + Vector2(0, tall / 2.0)
	_straight(middle - half, middle + half, 1.7, paint["wood_light"])
	if o.get("cross", false):
		_straight(middle + half * Vector2(-1, 1), middle + half * Vector2(1, -1), 1.7, paint["wood_light"])
	for n: float in [-1, 1]:  # the boards of the lid
		_straight(at + Vector2(n * wide / 6.0, tall + 1), at + Vector2(n * wide / 6.0, tall + float(o["deep"]) - 1), 0.5, paint["wood"])


func sack(at: Vector2, o: Dictionary) -> void:
	var big: float = o.get("size", 1.0)
	var color := _color(o, "color", "sack")
	pen.limb(_v(at + Vector2(-2.5, 24) * big), _v(at + Vector2(0, 21) * big), _v(at + Vector2(2.5, 24) * big), 2.4 * big, 2.4 * big, color)
	pen.ball(_v(at + Vector2(0, 9.5) * big), Vector3(10.5, 9.5, 1) * big, color)
	pen.limb(_v(at + Vector2(0, 10) * big), _v(at + Vector2(0, 14) * big), _v(at + Vector2(0, 18) * big), 8 * big, 3 * big, color, false)
	_straight(at + Vector2(-2.6, 19.5) * big, at + Vector2(2.6, 19.5) * big, 1.1 * big, paint["wood_dark"])
	_stroke(at + Vector2(-4, 13) * big, at + Vector2(-5, 10) * big, at + Vector2(-5, 7) * big, 0.6, 0.5, color.darkened(0.25))


func chest(at: Vector2, o: Dictionary) -> void:
	var open: bool = o.get("open", false)
	if open:  # the lid is behind, seen from inside
		_rect(at + Vector2(0, 14), 27, 14, 5, paint["wood"], true)
		_rect(at + Vector2(0, 14), 22, 11, 3, paint["wood_dark"])
		_next()
	_rect(at, 27, 15 if open else 13, 2, paint["wood"], true)
	_rect(at + Vector2(12, 0), 3, 13, 1, paint["wood"] * SHADE)
	if open:
		_rect(at + Vector2(0, 11), 23, 5, 1.5, PuppetPen.INK)
		for coin: Array in [[-8, 13], [8, 13], [-3, 14.5], [4, 15], [0, 12.5]]:
			_oval(at + Vector2(coin[0], coin[1]), Vector2(3.4, 2.6), paint["gold"], false, true)
		_oval(at + Vector2(-3, 15.5), Vector2(1.2, 0.7), Color.WHITE)
	else:
		_next()
		_rect(at + Vector2(0, 11), 29, 12, 5.5, paint["wood_light"], true)
		_rect(at + Vector2(0, 11), 29, 4, 1.5, paint["wood"])
	for x: float in [-8.5, 8.5]:
		_rect(at + Vector2(x, 0.5), 3, 11 if open else 22, 0.8, paint["iron"])
	_next()
	_rect(at + Vector2(0, 5.5), 6, 7, 1.5, paint["gold"], true)
	_oval(at + Vector2(0, 9), Vector2(1.1, 1.3), PuppetPen.INK)


func wheel(at: Vector2, o: Dictionary) -> void:
	var radius: float = o["size"]
	_oval(at, Vector2(radius, radius), paint["wood_light"], true)
	_oval(at, Vector2(radius, radius) * 0.72, paint["wood_dark"])
	for n in 3:
		var way := Vector2.from_angle(n * PI / 3.0 + 0.3) * radius * 0.75
		_straight(at - way, at + way, 0.9, paint["wood_light"])
	_oval(at, Vector2(radius, radius) * 0.24, paint["iron"], true)


## A round wall of stone, seen a little from above. "inside" is what it holds.
func basin(at: Vector2, o: Dictionary) -> void:
	var wide: float = o["wide"]
	var flat := wide * 0.34
	var tall: float = o["tall"]
	var stone := _color(o, "color", "stone")
	var middle := at + Vector2(0, flat)
	pen.ball(_v(middle), Vector3(wide, flat, 0), stone)
	_rect(middle, wide * 2, tall, 0, stone, true)
	_rect(middle + Vector2(wide * 0.86, -flat * 0.3), wide * 0.28, tall + flat * 0.3, 0, stone * SHADE)
	for row in 2:
		for n in 5:
			var side := (n - 2 + (0.5 if row == 0 else 0.0)) / 2.6
			var y := at.y + flat * (1.0 - sqrt(1.0 - side * side)) + tall * row * 0.5
			_straight(Vector2(at.x + side * wide, y + 1.5), Vector2(at.x + side * wide, y + tall * 0.5 - 0.5), 0.5, stone.darkened(0.25))
	_stroke(at + Vector2(-wide, tall * 0.5 + flat), at + Vector2(0, tall * 0.5 - flat * 1.1), at + Vector2(wide, tall * 0.5 + flat), 0.5, 0.5, stone.darkened(0.25))
	_next()
	_oval(middle + Vector2(0, tall), Vector2(wide, flat), _lit(stone), true)
	_oval(middle + Vector2(0, tall), Vector2(wide - 6.0, flat - 3.4), PuppetPen.INK)
	_oval(middle + Vector2(0, tall - 1.0), Vector2(wide - 7.2, flat - 4.6), _color(o, "inside", "water"))


# --- Furniture --------------------------------------------------------------

## [param at]: between its front legs. What is on it goes from "tall" up.
func table(at: Vector2, o: Dictionary) -> void:
	var wide: float = o["wide"]
	var tall: float = o["tall"]
	var deep: float = o["deep"]
	var color := _color(o, "color", "wood")
	var leg := minf(wide * 0.12, 5.0)
	for side: float in [-1, 1]:
		_rect(at + Vector2(side * (wide / 2.0 - leg * 1.4), deep * 0.35), leg, tall, 1, color.darkened(0.35), true)
	_next()
	for side: float in [-1, 1]:
		_rect(at + Vector2(side * (wide / 2.0 - leg * 0.9), 0), leg, tall, 1, color * SHADE, true)
	_next()
	_rect(at + Vector2(0, tall - 5), wide, deep + 5, 2.5, _lit(color), true)
	_rect(at + Vector2(0, tall - 5), wide, 5, 1.5, color)
	for n in range(1, int(o.get("planks", 3))):
		var y := at.y + tall + deep * n / float(o.get("planks", 3))
		_straight(Vector2(at.x - wide / 2.0 + 2, y), Vector2(at.x + wide / 2.0 - 2, y), 0.45, color)


func bed(at: Vector2, _o: Dictionary) -> void:
	_rect(at + Vector2(0, 40), 32, 18, 4, paint["wood"], true)
	_next()
	_rect(at, 30, 48, 3, paint["cloth"], true)
	_next()
	_rect(at + Vector2(0, 41), 21, 9, 4, Color.WHITE, true)
	_next()
	_rect(at + Vector2(0, 2), 31, 35, 3, paint["red"], true)
	_rect(at + Vector2(0, 30), 31, 7, 2.5, paint["cloth"])
	for x: float in [-7.5, 7.5]:
		_straight(at + Vector2(x, 9), at + Vector2(x, 28), 0.8, paint["red"].lightened(0.25))
	_straight(at + Vector2(-14, 19), at + Vector2(14, 19), 0.8, paint["red"].lightened(0.25))
	_next()
	_rect(at + Vector2(0, -3), 33, 12, 3, paint["wood"], true)
	_rect(at + Vector2(0, 6), 33, 3, 1.4, paint["wood_light"])


func anvil(at: Vector2, _o: Dictionary) -> void:
	_rect(at + Vector2(0, 13), 14, 4, 1.5, paint["iron"], true)
	_rect(at + Vector2(0, 14), 7, 8, 1, paint["iron"], true)
	_rect(at + Vector2(2, 20), 21, 8, 2, paint["iron"], true)
	_stroke(at + Vector2(-7, 24.3), at + Vector2(-11, 25), at + Vector2(-17, 26.5), 3.6, 0.7, paint["iron"], true)
	_rect(at + Vector2(2, 25), 21, 3, 1.4, paint["iron_light"])
	_straight(at + Vector2(-8, 26.6), at + Vector2(-13, 26.8), 0.8, paint["iron_light"])


## A striped roof ("second": its other colour) with a wavy edge. [param at]: the
## middle of its lower side.
func awning(at: Vector2, o: Dictionary) -> void:
	var stripes := 8
	var wide: float = o["wide"] / stripes
	var lean: float = o.get("lean", 0.12)  # how much narrower its top is
	var colours := [_color(o, "color", "red"), _color(o, "second", "cloth")]
	for n in stripes:
		pen.ball(_v(at + Vector2((n - (stripes - 1) / 2.0) * wide, 0)), Vector3(wide / 2.0, 6, 1), colours[n % 2] * SHADE, false)
	for n in stripes:
		var side := n - (stripes - 1) / 2.0
		var foot := at + Vector2((side - 0.5) * wide - 0.3, 0)
		var top := foot + Vector2(-side * wide * lean, o["tall"])
		pen.slab(_v(foot), _v(top), _v(top + Vector2(wide + 0.6, 0)), 0.0, colours[n % 2])


## A box of fruit on a stall.
func fruit(at: Vector2, o: Dictionary) -> void:
	for spot: Array in [[-4.5, 6.5], [4.5, 6.5], [0, 8.5]]:
		_oval(at + Vector2(spot[0], spot[1]), Vector2(4, 3.8), _color(o, "color", "red"), true, true)
		_oval(at + Vector2(spot[0] - 1.2, spot[1] + 1.3), Vector2(1.1, 0.8), _color(o, "color", "red").lightened(0.5))
	_next()
	_rect(at, 20, 6, 1.5, paint["wood_light"], true)


# --- What is on the tables --------------------------------------------------

func mug(at: Vector2, _o: Dictionary) -> void:
	_oval(at + Vector2(4.5, 4.5), Vector2(3, 3), paint["wood"], true)
	_rect(at, 8, 9, 1.5, paint["wood"], true)
	_oval(at + Vector2(0, 9), Vector2(4.4, 2.6), paint["cloth"], true)


func bread(at: Vector2, _o: Dictionary) -> void:
	_straight(at + Vector2(-5, 4), at + Vector2(5, 4), 4.2, paint["bread"], true)
	for x: float in [-4, 0, 4]:
		_straight(at + Vector2(x - 1, 5), at + Vector2(x + 1, 7), 0.8, paint["bread"].lightened(0.45))


func cheese(at: Vector2, _o: Dictionary) -> void:
	_oval(at + Vector2(0, 3.4), Vector2(7.5, 4.2), paint["gold"], true, true)
	_oval(at + Vector2(0, 5.2), Vector2(6.8, 2.8), paint["gold"].lightened(0.35))
	_oval(at + Vector2(-2, 5.4), Vector2(1.2, 0.7), paint["bread"])
	_oval(at + Vector2(2.6, 4.6), Vector2(1.0, 0.6), paint["bread"])


## A round flask, or a narrow bottle. With "bubbles", its liquid boils.
func flask(at: Vector2, o: Dictionary) -> void:
	var big: float = o.get("size", 1.0)
	var liquid := _color(o, "color", "potion")
	_straight(at + Vector2(0, 8) * big, at + Vector2(0, 14) * big, 1.9 * big, paint["glass"], true)
	if o.get("narrow", false):
		_rect(at, 7 * big, 10 * big, 2 * big, liquid, true)
		_rect(at + Vector2(-1.7, 2) * big, 1.6 * big, 6 * big, 0.7 * big, Color.WHITE)
	else:
		_oval(at + Vector2(0, 6) * big, Vector2(6.4, 6) * big, paint["glass"], true)
		_oval(at + Vector2(0, 4.6) * big, Vector2(5.6, 4.4) * big, liquid)
		_oval(at + Vector2(-2.6, 8) * big, Vector2(1.6, 1) * big, Color.WHITE, false, false, 0.7)
	_straight(at + Vector2(0, 15) * big, at + Vector2(0, 16) * big, 1.7 * big, paint["wood_dark"])
	if o.get("bubbles", false):
		_next()
		for n in 3:
			var t := fposmod(clock * 0.5 + n / 3.0, 1.0)
			var radius := 2.4 * sin(PI * t) + 0.2
			_oval(at + Vector2(sin(t * 7.0 + n) * 2.5, 17 + t * 16) * big, Vector2(radius, radius), liquid.lightened(0.3), true)


func candle(at: Vector2, o: Dictionary) -> void:
	var tall: float = o.get("tall", 8.0)
	_rect(at, 4.4, tall, 1.2, paint["cloth"], true)
	_next()
	var sway := sin(clock * 7.0 + at.x) * 0.7
	_stroke(at + Vector2(0, tall + 2.4), at + Vector2(0, tall + 4), at + Vector2(sway, tall + 7), 1.9, 0.3, paint["fire"], true)
	_oval(at + Vector2(0, tall + 2.4), Vector2(1.1, 1.4), paint["fire_light"])


func book(at: Vector2, _o: Dictionary) -> void:
	_rect(at, 27, 13, 1.5, paint["red"], true)
	for side: float in [-1, 1]:
		_rect(at + Vector2(side * 6.1, 1.6), 11.8, 11, 1.5, paint["cloth"])
		for y: float in [4.5, 7, 9.5]:
			_straight(at + Vector2(side * 6 - 3.6, y), at + Vector2(side * 6 + 3.6, y), 0.45, paint["stone_dark"])
	_straight(at + Vector2(0, 1.5), at + Vector2(0, 12.5), 0.5, paint["stone_dark"])


func quill(at: Vector2, _o: Dictionary) -> void:
	_stroke(at + Vector2(0, 5), at + Vector2(1, 12), at + Vector2(7, 19), 0.9, 2.2, Color.WHITE, true)
	_next()
	_rect(at + Vector2(0, 0), 8, 6, 2, paint["blue"], true)


func gear(at: Vector2, o: Dictionary) -> void:
	var radius: float = o.get("size", 5.0)
	var color := _color(o, "color", "iron_light")
	for n in 4:
		var way := Vector2.from_angle(n * PI / 4.0) * (radius + 1.8)
		_straight(at - way, at + way, 1.3, color, true)
	_oval(at, Vector2(radius, radius), color, true)
	_oval(at, Vector2(radius, radius) * 0.4, PuppetPen.INK)


## A cut stone.
func gem(at: Vector2, o: Dictionary) -> void:
	var big: float = o.get("size", 1.0)
	var color := _color(o, "color", "red")
	_stroke(at + Vector2(0, 3) * big, at + Vector2(0, 2) * big, at + Vector2(0, 0.4) * big, 3.2 * big, 0.4, color, true)
	_rect(at + Vector2(0, 3) * big, 8 * big, 3 * big, 1.2 * big, color.lightened(0.3), true)
	_oval(at + Vector2(-1.6, 4.6) * big, Vector2(1.2, 0.6) * big, Color.WHITE)


func magnifier(at: Vector2, _o: Dictionary) -> void:
	_straight(at + Vector2(0, 0.5), at + Vector2(0, 9), 1.2, paint["gold"], true)
	_oval(at + Vector2(0, 15), Vector2(6.5, 6.5), paint["gold"], true)
	_oval(at + Vector2(0, 15), Vector2(4.6, 4.6), paint["glass"])
	_oval(at + Vector2(-1.6, 16.8), Vector2(1.5, 0.9), Color.WHITE, false, false, 0.7)


func hammer(at: Vector2, _o: Dictionary) -> void:
	_straight(at, at + Vector2(12, 3), 1.3, paint["wood_dark"], true)
	_straight(at + Vector2(11, 7), at + Vector2(13, -1), 2.6, paint["iron"], true)


# --- Things that hang or lean -----------------------------------------------

## A board that points to one side ("way": 1 right, -1 left).
func arrow(at: Vector2, o: Dictionary) -> void:
	var way: float = o["way"]
	_rect(at + Vector2(-way * 2, -4), 22, 8, 1, paint["wood_light"], true)
	_stroke(at + Vector2(way * 8.6, 0), at + Vector2(way * 11, 0), at + Vector2(way * 15.5, 0), 3.7, 0.3, paint["wood_light"], true)
	_straight(at + Vector2(-way * 9, 0), at + Vector2(way * 6, 0), 0.8, paint["wood_dark"])


## A sheet with something written, and sometimes a wax seal.
func paper(at: Vector2, o: Dictionary) -> void:
	var wide: float = o.get("wide", 10.0)
	var tall: float = o.get("tall", 12.0)
	var turn: float = o.get("turn", 0.0)
	board(at, {"wide": wide, "tall": tall, "turn": turn, "color": o.get("color", "cloth"), "corner": 0.8})
	for n in 2:
		var middle := at + Vector2(0, tall * (0.2 - n * 0.24)).rotated(turn)
		var half := Vector2(wide * 0.3, 0).rotated(turn)
		_straight(middle - half, middle + half, 0.5, paint["stone_dark"])
	if o.get("seal", false):
		_oval(at + Vector2(wide * 0.22, -tall * 0.36).rotated(turn), Vector2(1.7, 1.7), paint["red"])


## A bunch of herbs, upside down.
func herbs(at: Vector2, o: Dictionary) -> void:
	var color := _color(o, "color", "leaf")
	for side: float in [-1, 1, 0]:
		_stroke(at, at + Vector2(side * 1.2, -5), at + Vector2(side * 3.4, -12.5 - (1.0 - absf(side)) * 2.0), 0.9, 1.9, color, true)
	_straight(at + Vector2(-1.4, -3), at + Vector2(1.4, -3), 0.9, paint["cloth"])


## A skin stretched with ropes. [param at]: its centre.
func hide(at: Vector2, o: Dictionary) -> void:
	var half := Vector2(o["wide"], o["tall"]) / 2.0
	var corners := [Vector2(-1, 1), Vector2(1, 1), Vector2(-1, -1), Vector2(1, -1)]
	for corner: Vector2 in corners:
		_straight(at + corner * half * 0.8, at + corner * (half + Vector2(6, 6)), 0.6, paint["cloth"], true)
	_next()
	for corner: Vector2 in corners:  # the legs
		_straight(at + corner * half * 0.6, at + corner * (half - Vector2(2, 2)), 3.2, paint["leather"], true)
	_rect(at - Vector2(0, half.y * 0.84), half.x * 1.62, half.y * 1.68, 6, paint["leather"], true)
	_straight(at + Vector2(0, half.y * 0.7), at + Vector2(0, half.y), 4, paint["leather"], true)
	_rect(at - Vector2(0, half.y * 0.6), half.x * 1.2, half.y * 1.2, 7, _lit(paint["leather"]))
	for spot: Vector2 in [Vector2(-0.25, 0.25), Vector2(0.2, -0.1), Vector2(-0.1, -0.32)]:
		_straight(at + spot * half, at + spot * half + Vector2(4, 1), 0.7, paint["leather"])


## The threads of a loom and the cloth already made. [param at]: the foot of the cloth.
func weave(at: Vector2, o: Dictionary) -> void:
	var wide: float = o["wide"]
	var tall: float = o["tall"]
	_rect(at, wide, tall, 0.5, paint["wood_dark"], true)
	for n in 9:
		var x := at.x + (n - 4) * wide / 9.0
		_straight(Vector2(x, at.y + 2), Vector2(x, at.y + tall - 1), 1.1, paint["cloth"])
	_rect(at, wide, tall * 0.5, 0.5, _color(o, "color", "blue"))
	_rect(at + Vector2(0, tall * 0.3), wide, 3, 0, paint["cloth"])
	_rect(at + Vector2(0, tall * 0.12), wide, 2, 0, paint["gold"])


func sword(at: Vector2, _o: Dictionary) -> void:
	_stroke(at, at + Vector2(0, 12), at + Vector2(0, 25), 2.0, 2.0, paint["steel"], true)
	_straight(at + Vector2(-0.6, 3), at + Vector2(-0.6, 22), 0.5, Color.WHITE)
	_next()
	_straight(at + Vector2(-4.5, 26), at + Vector2(4.5, 26), 1.3, paint["gold"], true)
	_straight(at + Vector2(0, 28), at + Vector2(0, 32), 1.3, paint["wood_dark"], true)


func spear(at: Vector2, o: Dictionary) -> void:
	var tall: float = o["tall"]
	_straight(at, at + Vector2(0, tall), 1.3, paint["wood_light"], true)
	_next()
	_stroke(at + Vector2(0, tall + 1), at + Vector2(0, tall + 4), at + Vector2(0, tall + 10), 2.8, 0.3, paint["steel"], true)


func shield(at: Vector2, o: Dictionary) -> void:
	var radius: float = o["size"]
	_oval(at, Vector2(radius, radius), paint["iron_light"], true, true)
	_oval(at, Vector2(radius, radius) * 0.76, _color(o, "color", "blue"))
	_oval(at, Vector2(radius, radius) * 0.24, paint["iron_light"], true)


# --- Earth, stone and wood ---------------------------------------------------

## A stone with a lit top. [param at]: the middle of its foot.
func rock(at: Vector2, o: Dictionary) -> void:
	var wide: float = o["wide"]
	var tall: float = o["tall"]
	var stone := _color(o, "color", "stone")
	_oval(at + Vector2(0, tall / 2.0), Vector2(wide, tall) / 2.0, stone, true, true)
	_oval(at + Vector2(-wide * 0.1, tall * 0.72), Vector2(wide * 0.26, tall * 0.13), stone.lightened(0.3), false, false, 0.1)


## A heap of earth or hay, with its strands.
func mound(at: Vector2, o: Dictionary) -> void:
	var wide: float = o["wide"]
	var tall: float = o["tall"]
	var color := _color(o, "color", "earth")
	var foot := tall * 0.32
	var side := Vector2(wide / 2.0 - foot, 0)
	if o.get("straw", false):  # some stick out
		for angle: float in [0.05, 0.75, 1.35, 1.6, 1.85, 2.5, 3.1]:
			var way := Vector2.from_angle(angle)
			var skin := at + Vector2(0, tall * 0.45) + way * Vector2(wide * 0.36, tall * 0.5)
			_stroke(skin - way * 5.0, skin + way * 2.0, skin + way * 5.0 - Vector2(0, 2.5), 2.6, 0.5, color, true)
	_straight(at + Vector2(0, foot) - side, at + Vector2(0, foot) + side, foot, color, true)
	pen.ball(_v(at + Vector2(0, tall * 0.5)), Vector3(wide * 0.39, tall * 0.5, 1), color)
	_oval(at + Vector2(-wide * 0.1, tall * 0.76), Vector2(wide * 0.17, tall * 0.1), _lit(color), false, false, 0.2)
	if o.get("straw", false):
		for spot: Array in [[-0.34, 0.2], [-0.24, 0.45], [-0.1, 0.25], [0.02, 0.55], [0.12, 0.2], [0.2, 0.42]]:
			var from := at + Vector2(wide * spot[0], tall * spot[1])
			_stroke(from, from + Vector2(2, 3.5), from + Vector2(6, 4), 0.8, 0.6, color.darkened(0.25))


## A gravestone or a cross of "color", of "tall" by "wide".
func cross(at: Vector2, o: Dictionary) -> void:
	var tall: float = o["tall"]
	var wide: float = o["wide"]
	var width: float = o.get("width", 5.0)
	var color := _color(o, "color", "stone")
	_rect(at, width, tall, 1.2, color, true)
	_rect(at + Vector2(0, tall * 0.62), wide, width, 1.2, color, true)
	_rect(at + Vector2(width * 0.32, 0), width * 0.36, tall * 0.62, 0.6, color * SHADE)
	_rect(at + Vector2(0, tall * 0.62), wide, width * 0.3, 0.6, color * SHADE)


## A stretch of fence from one side of its tile to the other. Its posts stand on
## both edges, so those of two stretches in a row fall one over the other and the
## joint is not seen. "long": what the tile measures; "down": it goes away from us.
func fence(at: Vector2, o: Dictionary) -> void:
	var half: float = o["long"] / 2.0
	if o.get("down", false):
		var away := Vector2(0, half)
		post(at + away, {})
		_next()
		_straight(at + away + Vector2(0, 12), at - away + Vector2(0, 12), 2.1, paint["wood_light"], true)
		_next()
		post(at - away, {})
		return
	var side := Vector2(half, 0)
	for y: float in [6.0, 14.0]:
		_straight(at - side + Vector2(0, y), at + side + Vector2(0, y), 2.1, paint["wood_light"], true)
	_next()
	post(at - side, {})
	post(at + side, {})


func post(at: Vector2, _o: Dictionary) -> void:
	_rect(at, 6, 21, 2.5, paint["wood"], true)
	_rect(at + Vector2(0, 18), 6, 3, 1.4, paint["wood_light"])


func tuft(at: Vector2, o: Dictionary) -> void:
	for x: float in [-3, 0, 3]:
		_stroke(at + Vector2(x * 0.5, 0), at + Vector2(x * 0.8, 3), at + Vector2(x * 1.6, 7 - absf(x) * 0.7), 1.5, 0.4, _color(o, "color", "leaf"), true)


## Logs piled up, seen by their ends.
func logs(at: Vector2, o: Dictionary) -> void:
	var radius: float = o["size"]
	for row in int(o["rows"]):
		var count := int(o["count"]) - row
		_next()
		for n in count:
			var middle := at + Vector2((n - (count - 1) / 2.0) * radius * 2.0, radius + row * radius * 1.72)
			_oval(middle, Vector2(radius, radius), paint["wood_dark"], true)
			_oval(middle, Vector2(radius, radius) * 0.78, paint["wood_light"])
			_oval(middle, Vector2(radius, radius) * 0.32, paint["wood"])


## A crystal with a lit side. [param at]: its lower tip.
func crystal(at: Vector2, o: Dictionary) -> void:
	var tall: float = o["tall"]
	var wide: float = o["wide"]
	var color := _color(o, "color", "rift")
	var tip := at + Vector2(o.get("lean", 0.0), tall)
	var middle := at.lerp(tip, 0.55)
	_stroke(at, at.lerp(middle, 0.5), middle, wide * o.get("foot", 0.7), wide, color, true)
	_stroke(middle, middle.lerp(tip, 0.5), tip, wide, 0.3, color, true)
	_stroke(at.lerp(middle, 0.3) - Vector2(wide * 0.35, 0), middle - Vector2(wide * 0.45, 0), middle.lerp(tip, 0.6), wide * 0.2, 0.4, color.lightened(0.5))


## An open boat seen from its side and a little from above.
func boat(at: Vector2, o: Dictionary) -> void:
	var half: float = o["wide"] / 2.0
	var wood: Color = paint["wood"]
	for side: float in [-1, 1]:
		_stroke(at + Vector2(side * half * 0.6, 14), at + Vector2(side * half * 0.86, 16), at + Vector2(side * (half - 1.5), 27), 6, 1.5, wood, true)
	pen.ball(_v(at + Vector2(0, 15)), Vector3(half * 0.9, 15, 1), wood)
	for y: float in [6, 11]:
		_stroke(at + Vector2(-half * 0.78, y + 5), at + Vector2(0, y - 7), at + Vector2(half * 0.78, y + 5), 0.6, 0.6, wood.darkened(0.28))
	_next()
	_oval(at + Vector2(0, 20), Vector2(half * 0.93, 9), paint["wood_light"], true)
	_oval(at + Vector2(0, 20), Vector2(half * 0.8, 6.4), paint["wood_dark"])
	for x: float in [-10, 9]:
		_rect(at + Vector2(x, 14.5), 6, 11.5, 1, paint["wood_light"])


# --- What moves -------------------------------------------------------------

## Fire of "tall" pixels: three tongues that never do the same.
func flame(at: Vector2, o: Dictionary) -> void:
	var tall: float = o["tall"]
	var wide := tall * float(o.get("wide", 0.32))
	for side: float in [-1, 1]:
		var lick := sin(clock * 8.3 + side * 2.0 + at.x)
		var foot := at + Vector2(side * wide * 0.7, wide * 0.6)
		_stroke(foot, foot + Vector2(side * wide * 0.7, tall * 0.2), foot + Vector2(side * wide * 0.35 + lick * 1.5, tall * (0.5 + 0.08 * lick)), wide * 0.6, 0.4, paint["fire"], true)
	var sway := sin(clock * 6.1 + at.x) * wide * 0.35
	var high := tall * (1.0 + 0.07 * sin(clock * 11.0 + at.x))
	_stroke(at + Vector2(0, wide), at + Vector2(-sway, high * 0.55), at + Vector2(sway, high), wide, 0.5, paint["fire"], true)
	_stroke(at + Vector2(0, wide * 0.75), at + Vector2(-sway * 0.6, high * 0.4), at + Vector2(sway * 0.6, high * 0.68), wide * 0.66, 0.4, paint["fire_light"])
	_oval(at + Vector2(0, wide * 0.65), Vector2(wide * 0.36, wide * 0.42), Color("fff6d0"))
	pen.glow(Vector2(at.x, -at.y - tall * 0.45), Vector2(tall, tall) * 1.1, Color(paint["fire"], 0.24))


## Sparks, steam or spirits that rise and vanish.
func motes(at: Vector2, o: Dictionary) -> void:
	var count: int = o["count"]
	for n in count:
		var t := fposmod(clock * float(o.get("speed", 0.4)) + n / float(count), 1.0)
		var x := sin(n * 2.4 + t * 5.0) * float(o["wide"]) / 2.0
		var radius := float(o.get("size", 1.6)) * sin(PI * t) + 0.05
		_oval(at + Vector2(x, t * float(o["tall"])), Vector2(radius, radius), _color(o, "color", "fire"), o.get("outlined", false))


## Water that falls to both sides from the edges of a bowl "from" wide.
func jets(at: Vector2, o: Dictionary) -> void:
	var to := Vector2(float(o["wide"]) / 2.0, -float(o["tall"]))
	var from := Vector2(float(o["from"]) / 2.0, 0)
	var bend := Vector2(to.x + 1.0, 4.0)
	for side: float in [-1, 1]:
		var mirror := Vector2(side, 1)
		_stroke(at + from * mirror, at + bend * mirror, at + to * mirror, 1.4, 2.3, paint["water_light"], true)
		for n in 2:
			var t := fposmod(clock * 0.9 + n / 2.0, 1.0)
			_oval(at + from.lerp(bend, t).lerp(bend.lerp(to, t), t) * mirror, Vector2(1.1, 1.8), Color.WHITE)


## Rings that grow in the water and fade.
func ripples(at: Vector2, o: Dictionary) -> void:
	for side: float in [-1, 1]:
		for n in 2:
			var t := fposmod(clock * 0.6 + n / 2.0 + side * 0.2, 1.0)
			var middle := at + Vector2(side * float(o["wide"]) / 2.0, 0)
			var radii := Vector2(2.0 + 6.0 * t, 0.8 + 2.2 * t)
			_oval(middle, radii, Color(paint["water_light"], 1.0 - t))
			_oval(middle, (radii - Vector2(1.2, 0.8)).max(Vector2(0.1, 0.1)), paint["water"])


# --- Cloth ------------------------------------------------------------------

## A flag that waves from its pole or, with "hangs", from a bar. [param at]: its
## upper left corner. "field" has its colours by rows; "cuts", how far
## down each row but the last one ends; "charges", what it has painted: [shape,
## across, down (0 to 1), size, colour]; "tails", the points it ends in: [across,
## half its width, length].
func cloth(at: Vector2, o: Dictionary) -> void:
	var size := Vector2(o["wide"], o["tall"])
	var field: Array = o["field"]
	var cuts: Array = o.get("cuts", [0.5] if field.size() == 2 else [])
	var hangs: bool = o.get("hangs", false)
	var strips: int = o.get("strips", 8)
	for tail: Array in o.get("tails", []):
		var colours: Array = field[-1]
		var from := _on_cloth(at, size, tail[0], 0.97, hangs)
		var to := _on_cloth(at, size, tail[0], 1.0 + tail[2] / size.y, hangs)
		_stroke(from, (from + to) / 2.0, to, tail[1], 0.3, _color({"color": colours[int(tail[0] * colours.size())]}, "color", "cloth"), true)
	for n in strips:
		var left := n / float(strips)
		var right := (n + 1.15) / strips if n < strips - 1 else 1.0
		var fold := sin(left * 7.0 + 1.0) if hangs else cos(left * WAVES - clock * WAVE_SPEED)
		for row in range(field.size() - 1, -1, -1):
			var colours: Array = field[row]
			var color := _color({"color": colours[n * colours.size() / strips]}, "color", "cloth")
			var top: float = cuts[row - 1] if row > 0 else 0.0
			var bottom: float = cuts[row] if row < cuts.size() else 1.0
			pen.slab(_v(_on_cloth(at, size, left, bottom, hangs)), _v(_on_cloth(at, size, left, top, hangs)),
					_v(_on_cloth(at, size, right, top, hangs)), 0.0, color * SHADE if fold > 0.55 else color)
	for charge: Array in o.get("charges", []):
		call(charge[0], _on_cloth(at, size, charge[1], charge[2], hangs), {"size": charge[3], "color": charge[4]})


## Where a point of a cloth is now. It does not move where it is fastened.
func _on_cloth(at: Vector2, size: Vector2, across: float, down: float, hangs: bool) -> Vector2:
	var place := at + Vector2(across, -down) * size
	if hangs:
		return place + Vector2(sin(clock * 2.2) * 2.6 * down, 0)
	return place + Vector2(0, sin(across * WAVES - clock * WAVE_SPEED) * 2.4 * minf(across * 1.6, 1.0))


func castle(at: Vector2, o: Dictionary) -> void:
	var big: float = o["size"]
	var color := _color(o, "color", "gold")
	_rect(at + Vector2(0, -4) * big, 9 * big, 5 * big, 0, color)
	for x: float in [-3.4, 0, 3.4]:
		_rect(at + Vector2(x, 0) * big, 2.4 * big, (5.0 if x == 0.0 else 3.4) * big, 0, color)
	_rect(at + Vector2(0, -4) * big, 2.2 * big, 2.8 * big, 0.8 * big, _color(o, "door", "blue"))


## A lion standing on its hind legs.
func lion(at: Vector2, o: Dictionary) -> void:
	var big: float = o["size"]
	var color := _color(o, "color", "purple")
	_stroke(at + Vector2(2, -2) * big, at + Vector2(1, 0) * big, at + Vector2(-0.6, 2) * big, 1.4 * big, 1.9 * big, color)
	_oval(at + Vector2(-1.0, 3.3) * big, Vector2(2.3, 2.3) * big, color)
	_straight(at + Vector2(-2, 3.6) * big, at + Vector2(-3.8, 3.4) * big, 1.0 * big, color)
	for leg: Array in [[-1, 1.8, -5, 1.2], [-0.4, 0, -4.4, -1.8], [1.6, -2, -0.6, -5], [2.2, -2, 3.6, -5]]:
		_straight(at + Vector2(leg[0], leg[1]) * big, at + Vector2(leg[2], leg[3]) * big, 0.75 * big, color)
	_stroke(at + Vector2(2.6, -2) * big, at + Vector2(6.8, -1) * big, at + Vector2(4, 3.6) * big, 0.5 * big, 0.5 * big, color)
	_oval(at + Vector2(3.9, 4) * big, Vector2(0.9, 1.2) * big, color)


## A fleur-de-lis.
func lily(at: Vector2, o: Dictionary) -> void:
	var big: float = o["size"]
	var color := _color(o, "color", "gold")
	_stroke(at + Vector2(0, -3.4) * big, at, at + Vector2(0, 4) * big, 1.0 * big, 0.5 * big, color)
	_oval(at + Vector2(0, 1.4) * big, Vector2(1.3, 2.2) * big, color)
	for side: float in [-1, 1]:
		_stroke(at + Vector2(side * 0.6, -1.4) * big, at + Vector2(side * 2.4, 3.6) * big, at + Vector2(side * 3.5, 0.4) * big, 0.8 * big, 0.8 * big, color)


## A small shield with its five white coins.
func quina(at: Vector2, o: Dictionary) -> void:
	var big: float = o["size"]
	_stroke(at + Vector2(0, 1.0) * big, at, at + Vector2(0, -2.6) * big, 2.7 * big, 0.6 * big, _color(o, "color", "blue"))
	_rect(at + Vector2(0, 0.8) * big, 5.4 * big, 2.6 * big, 0.3, _color(o, "color", "blue"))
	for spot: Vector2 in [Vector2(-1.3, 2), Vector2(1.3, 2), Vector2(0, 0.6), Vector2(0, -1.6)]:
		_oval(at + spot * big, Vector2(0.6, 0.6) * big, Color.WHITE)


## The mark of the Seal: a closed ring with its cross.
func seal(at: Vector2, o: Dictionary) -> void:
	var big: float = o["size"]
	var color := _color(o, "color", "blue")
	_oval(at, Vector2(6, 6) * big, color)
	_oval(at, Vector2(4.4, 4.4) * big, paint["cloth"])
	_straight(at + Vector2(-4, 0) * big, at + Vector2(4, 0) * big, 0.9 * big, color)
	_straight(at + Vector2(0, -4) * big, at + Vector2(0, 4) * big, 0.9 * big, color)


## The mark of the Veil: a tear that is also an eye.
func tear(at: Vector2, o: Dictionary) -> void:
	var big: float = o["size"]
	for way: float in [-1, 1]:
		_stroke(at, at + Vector2(0, way * 4) * big, at + Vector2(0, way * 8) * big, 4 * big, 0.3, _color(o, "color", "cloth"))
	_oval(at, Vector2(2.4, 3.2) * big, paint["rift_dark"])
	_oval(at + Vector2(0, 0.6) * big, Vector2(0.9, 1.2) * big, _color(o, "color", "cloth"))


# --- The Breaches -----------------------------------------------------------

## The tear in the Veil: a crack in the air that beats, with the night of the
## Otherworld inside. [param at]: its lower tip.
func rift(at: Vector2, o: Dictionary) -> void:
	var tall: float = o["tall"]
	var beat := 1.0 + 0.07 * sin(clock * 2.6)
	var spine := [Vector2(-3, 0), Vector2(7, 0.24), Vector2(-6, 0.5), Vector2(5, 0.74), Vector2(-1, 1.0)]
	var widths := [0.3, 9.0, 14.0, 8.5, 0.3]
	var points: Array[Vector2] = []
	for n in spine.size():
		points.append(at + Vector2(spine[n].x + sin(clock * 1.9 + n * 1.7) * 1.8, spine[n].y * tall))
	var layers := [[4.6, _color(o, "color", "rift_light")], [2.0, _color(o, "middle", "rift")], [-1.6, _color(o, "inside", "rift_dark")]]
	for layer: Array in layers:
		var more: float = layer[0]
		var wides := widths.map(func(wide: float) -> float: return wide * beat + more if wide > 1.0 else maxf(more * 0.3, 0.2))
		for n in points.size() - 1:
			pen.limb(_v(points[n]), _v((points[n] + points[n + 1]) / 2.0), _v(points[n + 1]), wides[n], wides[n + 1], layer[1], false, more > 4.0)
		if more > 0.0:  # the cracks that open to the sides
			for crack: Array in [[1, 1, 17.0, 9.0], [2, -1, 19.0, 7.0], [2, 1, 21.0, -5.0], [3, -1, 16.0, 11.0]]:
				var from := points[crack[0]]
				var reach: float = crack[2] + widths[crack[0]] * 0.5 + sin(clock * 3.1 + crack[2]) * 2.0
				_stroke(from, from + Vector2(crack[1] * reach * 0.5, crack[3] * 0.2), from + Vector2(crack[1] * reach, crack[3]), 3.0 + more, more * 0.12, layer[1], more > 4.0)
	for n in 5:  # stars on the other side
		var place := points[1].lerp(points[3], n / 4.0) + Vector2(sin(n * 2.6) * 4.0, 0)
		var twinkle := 0.7 + 0.5 * absf(sin(clock * 2.0 + n * 1.3))
		_oval(place, Vector2(twinkle, twinkle), Color.WHITE)
	pen.glow(Vector2(at.x, -at.y - tall * 0.5), Vector2(tall * 0.55, tall * 0.68), Color(_color(o, "middle", "rift"), 0.3))


## A stone that floats, with the light of the Otherworld in its cracks.
func debris(at: Vector2, o: Dictionary) -> void:
	var wide: float = o["wide"]
	var tall: float = o["tall"]
	var place := at + Vector2(0, sin(clock * 1.8 + at.x) * 2.2)
	_stroke(place + Vector2(0, -tall * 0.08), place + Vector2(wide * 0.02, -tall * 0.3), place + Vector2(wide * 0.1, -tall * 0.5), wide * 0.38, wide * 0.09, paint["stone_dark"], true)
	_stroke(place + Vector2(-wide * 0.24, 0), place + Vector2(0, tall * 0.12), place + Vector2(wide * 0.26, -tall * 0.02), tall * 0.22, tall * 0.19, paint["stone"], true)
	_oval(place + Vector2(-wide * 0.02, tall * 0.14), Vector2(wide * 0.36, tall * 0.1), paint["stone_light"], false, false, -0.06)
	_stroke(place + Vector2(-wide * 0.12, -tall * 0.02), place + Vector2(wide * 0.02, -tall * 0.15), place + Vector2(0, -tall * 0.36), 0.9, 0.5, paint["teal"])
	_stroke(place + Vector2(-wide * 0.02, -tall * 0.14), place + Vector2(wide * 0.12, -tall * 0.06), place + Vector2(wide * 0.24, -tall * 0.14), 0.8, 0.4, paint["teal"])
