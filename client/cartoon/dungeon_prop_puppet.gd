class_name DungeonPropPuppet
extends SceneryPuppet
## What furnishes the dungeons: the mast of the ship, the skulls of the crypt,
## the great gear… Its card (client/data/dungeon_props_cartoon.json) says its
## shape and its colours; here is how each shape is drawn.
##
## All the props of a kind share their drawings. Those that move repeat a short
## loop: each moment of it is drawn once, the first time it is seen, and from
## then on moving is only changing one drawing for the next.
##
## The shapes are described on screen, with y going up from the ground. What is
## drawn first is behind.

const PROP_CARDS := "res://data/dungeon_props_cartoon.json"
const FPS := 12.0
## The same shade that puppet.gdshader puts on what is round.
const SHADE := Color(0.82, 0.74, 0.83)

static var _prop_cards := {}
static var _moments := {}  # "art:moment" -> Drawing

var _art := ""
var _loop := 1  # how many moments it has; 1: it does not move
var _start := 0  # so that a row of candles does not flicker at once
var _moment := -1
var _phase := 0.0  # 0 to 1 along the loop, while it is drawn
var _in_world := false


static func cards() -> Dictionary:
	if _prop_cards.is_empty():
		var read: Dictionary = JSON.parse_string(FileAccess.get_file_as_string(PROP_CARDS))
		for art: String in read["props"]:
			_prop_cards[art] = painted(read["props"][art])
	return _prop_cards


static func has_card(art: String) -> bool:
	return cards().has(art)


## [param art]: its id in world_objects.json. [param place]: where it stands.
func setup(art: String, place := Vector2.ZERO) -> void:
	_art = art
	_card = cards()[art]
	body_size = Vector2(_card["size"][0], _card["size"][1])
	_loop = int(_card.get("loop", 1))
	_start = absi(hash(Vector2i(place.round()))) % _loop
	show_moment(_start)


func _ready() -> void:
	set_process(_loop > 1)


func _process(delta: float) -> void:
	_until_draw -= delta
	if _until_draw > 0.0:
		return
	_until_draw = 1.0 / FPS
	if _in_sight():
		show_moment((_start + int(Time.get_ticks_msec() * FPS / 1000.0)) % _loop)


## How many different moments its loop has.
func loop_length() -> int:
	return _loop


func show_moment(moment: int) -> void:
	if moment == _moment:
		return
	_moment = moment
	_drawing = _drawing_of(moment)
	material = _drawing.in_world if _in_world else _drawing.plain
	var new_mesh := _mesh != _drawing.mesh
	if new_mesh:
		_mesh = _drawing.mesh
		RenderingServer.canvas_item_set_custom_rect(get_canvas_item(), true, reach())
		queue_redraw()
	if is_instance_valid(shadow):
		shadow.material = _drawing.shadow
		if new_mesh:
			shadow.show_mesh(_mesh, reach())


func _drawing_of(moment: int) -> Drawing:
	var name_of_drawing := "%s:%d" % [_art, moment]
	if not _moments.has(name_of_drawing):
		_pen = PuppetPen.new()  # the materials keep the list of the one before
		_random.seed = hash(_art)  # the same stones in every moment
		_phase = float(moment) / _loop
		_moments[name_of_drawing] = _draw_variant()
	return _moments[name_of_drawing]


func cast_shadow_in(layer: Node, body: Node2D = self) -> void:
	_in_world = true
	super(layer, body)
	if _card.get("on_wall", false):  # it does not stand on the ground
		shadow.cast = false
		shadow.visible = false


## Where its flame, its crystal or whatever shines is.
func light_height() -> float:
	return float(_card.get("light_at", body_size.y * 0.6))


# --- Helpers ----------------------------------------------------------------

## What comes next goes in front, with its own outline.
func _layer(pen: PuppetPen) -> void:
	pen.group(Vector3.ZERO)


## Back and forth [param times] in each loop, from -1 to 1.
func _wave(times := 1, shift := 0.0) -> float:
	return sin(TAU * (_phase * times + shift))


func _dim(color: Color) -> Color:
	return color * SHADE


func _limb(pen: PuppetPen, from: Vector2, bend: Vector2, to: Vector2, start: float, end: float, color: Color, shaded := true, outlined := true) -> void:
	pen.flat_limb(Vector2(from.x, -from.y), Vector2(bend.x, -bend.y), Vector2(to.x, -to.y), start, end, color, shaded, outlined)


func _rod(pen: PuppetPen, from: Vector2, to: Vector2, thick: float, color: Color, shaded := true, outlined := true) -> void:
	_limb(pen, from, (from + to) / 2.0, to, thick, thick, color, shaded, outlined)


## A long curve in two halves, so that its corners do not show.
func _long_limb(pen: PuppetPen, from: Vector2, bend: Vector2, to: Vector2, start: float, end: float, color: Color) -> void:
	var first := (from + bend) / 2.0
	var second := (bend + to) / 2.0
	var middle := (first + second) / 2.0
	_limb(pen, from, first, middle, start, (start + end) / 2.0, color)
	_limb(pen, middle, second, to, (start + end) / 2.0, end, color)


func _disc(pen: PuppetPen, at: Vector2, radii: Vector2, color: Color, shaded := true, outlined := true, turn := 0.0) -> void:
	pen.ellipse(Vector2(at.x, -at.y), radii, color, turn, shaded, outlined)


## A spot of colour on what is already drawn.
func _spot(pen: PuppetPen, at: Vector2, radii: Vector2, color: Color, turn := 0.0) -> void:
	_disc(pen, at, radii, color, false, false, turn)


func _slab(pen: PuppetPen, a: Vector2, b: Vector2, c: Vector2, corner: float, color: Color, outlined := true) -> void:
	pen.slab(_at(a.x, a.y), _at(b.x, b.y), _at(c.x, c.y), corner, color, outlined)


## A board with a shade on its right side.
func _box(pen: PuppetPen, from: Vector2, to: Vector2, corner: float, color: Color, shaded := true, outlined := true) -> void:
	_slab(pen, from, Vector2(from.x, to.y), to, corner, color, outlined)
	if shaded:
		var side := minf((to.x - from.x) * 0.22, 9.0)
		_slab(pen, Vector2(to.x - side, from.y), Vector2(to.x - side, to.y), to, minf(corner, side / 2.0), _dim(color), false)


## A front with its top, which is seen because we look from above.
func _block(pen: PuppetPen, from: Vector2, to: Vector2, deep: float, front: Color, top: Color, corner := 3.0) -> void:
	_box(pen, from, to + Vector2(0, deep), corner, front)
	_box(pen, Vector2(from.x, to.y), to + Vector2(0, deep), corner, top, false, false)


## A front that is wider above than below, or the other way round.
func _tapered(pen: PuppetPen, x: float, low: float, high: float, low_half: float, high_half: float, corner: float, color: Color, shaded := true) -> void:
	var middle := minf(high_half, 2.0 * low_half - high_half)
	for way: float in [-1.0, 1.0]:
		_slab(pen, Vector2(x + way * low_half, low), Vector2(x + way * high_half, high), Vector2(x - way * middle, high), corner, color)
	if shaded:
		var side := minf(low_half, high_half) * 0.4
		_slab(pen, Vector2(x + low_half, low), Vector2(x + high_half, high), Vector2(x + high_half - side, high), minf(corner, side / 2.0), _dim(color), false)


## A line with a dark edge of its own, to draw over anything.
func _wire(pen: PuppetPen, from: Vector2, bend: Vector2, to: Vector2, thick: float, color: Color) -> void:
	_limb(pen, from, bend, to, thick + 1.1, thick + 1.1, PuppetPen.INK, false, false)
	_limb(pen, from, bend, to, thick, thick, color, false, false)


## A tongue of fire that stands on [param at] and dances.
func _flame(pen: PuppetPen, at: Vector2, tall: float, shift := 0.0) -> void:
	var sway := _wave(1, shift) * tall * 0.16
	var tip := at + Vector2(sway, tall * (0.94 + 0.08 * _wave(2, shift)))
	var wide := tall * 0.27
	_layer(pen)
	_limb(pen, at + Vector2(0, wide), at + Vector2(-sway * 0.6, tall * 0.55), tip, wide, 0.4, _color("flame"), false)
	_limb(pen, at + Vector2(0, wide * 0.8), at + Vector2(0, tall * 0.35), at + (tip - at) * 0.55, wide * 0.55, 0.3, _color("core"), false, false)


func _candle(pen: PuppetPen, at: Vector2, tall: float, thick: float, shift := 0.0) -> void:
	_layer(pen)
	_rod(pen, at + Vector2(0, thick), at + Vector2(0, tall - thick), thick, _color("wax"))
	_flame(pen, at + Vector2(0, tall), 11.0, shift)


## Round, with big eyes and few teeth: more of a rascal than of a dead man.
func _skull(pen: PuppetPen, at: Vector2, radius: float, color: Color, turn := 0.0) -> void:
	var place := func(x: float, y: float) -> Vector2: return at + Vector2(x, y).rotated(turn) * radius
	_layer(pen)
	_disc(pen, place.call(0, -0.62), Vector2(0.6, 0.48) * radius, color, true, true, -turn)
	_disc(pen, at, Vector2(1.0, 0.86) * radius, color, true, true, -turn)
	for way: float in [-1.0, 1.0]:
		_spot(pen, place.call(way * 0.4, -0.12), Vector2(0.27, 0.32) * radius, PuppetPen.INK, -turn)
		_mark(pen, place.call(way * 0.2, -0.76), place.call(way * 0.2, -0.86), place.call(way * 0.2, -0.98), radius * 0.07, PuppetPen.INK)
	_spot(pen, place.call(0, -0.46), Vector2(0.1, 0.13) * radius, PuppetPen.INK, -turn)


func _bone(pen: PuppetPen, from: Vector2, to: Vector2, thick: float, color: Color) -> void:
	var side := (to - from).normalized().orthogonal() * thick * 0.85
	_layer(pen)
	_rod(pen, from, to, thick * 0.8, color)
	for knob: Vector2 in [from + side, from - side, to + side, to - side]:
		_disc(pen, knob, Vector2(thick, thick), color, false)


## Three round stones, to put at the foot of something.
func _rubble(pen: PuppetPen, x: float, y: float, big: float) -> void:
	for lump: Array in [[-0.8, 0.5, 0.7], [0.85, 0.45, 0.62], [0.0, 0.3, 0.8]]:
		_layer(pen)
		_stone(pen, x + lump[0] * big, y - lump[2] * big * 0.3, lump[2] * big, lump[2] * big)


## The plinth and the capital that all the columns have.
func _column_ends(pen: PuppetPen, top: float) -> void:
	_layer(pen)
	_block(pen, Vector2(-29, 0), Vector2(29, 11), 9.0, _color("color"), _color("light"))
	_layer(pen)
	_block(pen, Vector2(-23, 13), Vector2(23, 19), 4.0, _color("color"), _color("light"))
	_layer(pen)
	_box(pen, Vector2(-22, top - 20), Vector2(22, top - 11), 4.0, _color("color"))
	_layer(pen)
	_block(pen, Vector2(-28, top - 13), Vector2(28, top - 5), 5.0, _color("color"), _color("light"))


# --- 1. The ship ------------------------------------------------------------

func _ship_mast(pen: PuppetPen) -> void:
	pen.contact(Vector2(0, -14), Vector2(40, 17))
	var wood := _color("wood")
	var rope := _color("rope")
	var sail := _color("sail")
	for way: float in [-1.0, 1.0]:
		_layer(pen)
		_rod(pen, Vector2(way * 6, 168), Vector2(way * 32, 6), 0.8, rope, false)
	_layer(pen)
	_rod(pen, Vector2(0, 16), Vector2(0, 184), 7.5, wood)
	_mark(pen, Vector2(-2, 44), Vector2(-3, 52), Vector2(-2, 62), 0.9, _color("dark"))
	_layer(pen)
	_block(pen, Vector2(-28, 0), Vector2(28, 10), 10.0, wood, _color("light"))
	for x: float in [-21, 21]:
		_spot(pen, Vector2(x, 6), Vector2(1.8, 1.8), _color("dark"))
	for y: float in [27, 33, 39]:
		_layer(pen)
		_limb(pen, Vector2(-8, y + 1), Vector2(0, y - 4), Vector2(8, y + 1), 2.6, 2.6, rope)
	# The crow's nest.
	_layer(pen)
	_tapered(pen, 0, 166, 180, 11, 15, 2.5, wood)
	_mark(pen, Vector2(-13, 173), Vector2(0, 172), Vector2(13, 173), 0.9, _color("dark"))
	# What the storm left of the sail.
	_layer(pen)
	for tatter: Array in [[-38, 82, -41, 60, 7.0], [-23, 82, -20, 50, 9.0], [-4, 84, -8, 66, 9.0], [14, 84, 17, 54, 9.0], [33, 84, 37, 66, 9.0]]:
		_limb(pen, Vector2(tatter[0], tatter[1]), Vector2(tatter[0], tatter[3] + 10), Vector2(tatter[2], tatter[3]), tatter[4], 0.8, sail, false)
	_box(pen, Vector2(-45, 80), Vector2(43, 148), 6.0, sail)
	for x: float in [-27, -8, 12]:
		_mark(pen, Vector2(x, 144), Vector2(x + 5, 116), Vector2(x - 1, 80), 1.3, _dim(sail))
	_spot(pen, Vector2(18, 108), Vector2(8.5, 11), PuppetPen.INK, 0.4)
	_spot(pen, Vector2(18.6, 107), Vector2(6.6, 9.2), _color("dark"), 0.4)
	_box(pen, Vector2(-34, 94), Vector2(-18, 109), 2.0, _color("patch"), false)
	for stitch: Vector2 in [Vector2(-34, 105), Vector2(-34, 98), Vector2(-18, 105), Vector2(-18, 98)]:
		_mark(pen, stitch + Vector2(-2.5, 0), stitch, stitch + Vector2(2.5, 0), 0.8, PuppetPen.INK)
	_layer(pen)
	_rod(pen, Vector2(-50, 149), Vector2(50, 149), 4.2, wood)
	for x: float in [-34, -14, 14, 34]:
		_layer(pen)
		_rod(pen, Vector2(x, 144), Vector2(x, 154), 1.8, rope, false)


func _capstan(pen: PuppetPen) -> void:
	pen.contact(Vector2(0, -14), Vector2(36, 17))
	var wood := _color("wood")
	_layer(pen)
	_disc(pen, Vector2(0, 11), Vector2(27, 11), _color("dark"))
	_disc(pen, Vector2(0, 15), Vector2(25, 9), wood, false, false)
	_layer(pen)
	_rod(pen, Vector2(-24, 48), Vector2(24, 34), 2.7, _color("light"))
	_layer(pen)
	_box(pen, Vector2(-15, 14), Vector2(15, 42), 5.0, wood)
	for y: float in [18, 23.5, 29]:
		_layer(pen)
		_limb(pen, Vector2(-15, y + 2), Vector2(0, y - 5), Vector2(15, y + 2), 2.9, 2.9, _color("rope"))
	_layer(pen)
	_disc(pen, Vector2(0, 41), Vector2(20, 9), wood)
	_disc(pen, Vector2(0, 45), Vector2(20, 8.5), _color("light"), false)
	_spot(pen, Vector2(0, 45), Vector2(7, 3), _color("dark"))
	_layer(pen)
	_rod(pen, Vector2(-30, 33), Vector2(-15, 38), 2.9, _color("light"))
	_layer(pen)
	_rod(pen, Vector2(15, 43), Vector2(30, 48), 2.9, _color("light"))
	_layer(pen)
	_rod(pen, Vector2(5, 37), Vector2(10, 25), 3.1, _color("light"))


func _hammock(pen: PuppetPen) -> void:
	var cloth := _color("cloth")
	for way: float in [-1.0, 1.0]:
		pen.contact(Vector2(way * 29, 0), Vector2(8, 3.5))
		_layer(pen)
		_rod(pen, Vector2(way * 29, 3), Vector2(way * 29, 44), 3.2, _color("wood"))
		_layer(pen)
		_rod(pen, Vector2(way * 29, 37), Vector2(way * 20, 28), 1.1, _color("rope"), false)
	pen.contact(Vector2.ZERO, Vector2(20, 5), 0.3)
	_layer(pen)
	_limb(pen, Vector2(-20, 28), Vector2(0, 5), Vector2(20, 28), 6.5, 6.5, cloth)
	for down: float in [3.6, -0.6]:
		_limb(pen, Vector2(-21, 26 - down), Vector2(0, 3 - down), Vector2(21, 26 - down), 0.9, 0.9, _color("stripe"), false, false)
	# The inside, seen from above, with its pillow.
	_layer(pen)
	_limb(pen, Vector2(-17, 31), Vector2(0, 17), Vector2(17, 31), 2.6, 2.6, _color("inside"), false)
	_disc(pen, Vector2(0, 25), Vector2(11, 3.4), _color("inside"), false, false)
	_layer(pen)
	_disc(pen, Vector2(-12, 29), Vector2(6.5, 3.8), _color("pillow"), true, true, 0.5)


func _rope_coil(pen: PuppetPen) -> void:
	pen.contact(Vector2.ZERO, Vector2(18, 7))
	var rope := _color("rope")
	_layer(pen)
	_limb(pen, Vector2(8, 2), Vector2(15, -5), Vector2(19, 1), 2.4, 2.4, rope)
	for ring: Array in [[4.0, 14.5], [8.5, 13.5], [13.0, 12.0]]:
		_layer(pen)
		_disc(pen, Vector2(0, ring[0]), Vector2(ring[1], 6.4), rope)
		for x: float in [-8, -1, 6]:
			_mark(pen, Vector2(x - 1.5, ring[0] - 2.4), Vector2(x, ring[0] - 3.4), Vector2(x + 1, ring[0] - 5.2), 0.7, _color("dark"))
	_spot(pen, Vector2(0, 14.2), Vector2(6.8, 3.0), PuppetPen.INK)


## A crook with a lantern that swings with the ship.
func _ship_lantern(pen: PuppetPen) -> void:
	pen.contact(Vector2.ZERO, Vector2(11, 5))
	var iron := _color("iron")
	_layer(pen)
	_box(pen, Vector2(-7, -1), Vector2(7, 5), 2.5, iron)
	_limb(pen, Vector2(0, 4), Vector2(-1, 26), Vector2(-6, 48), 2.8, 2.4, iron)
	_limb(pen, Vector2(-6, 48), Vector2(-7, 64), Vector2(7, 60), 2.4, 1.8, iron)
	_hanging_lantern(pen, Vector2(7, 58), 0.16 * _wave())


## [param nail]: what it hangs from. [param swing]: in radians.
func _hanging_lantern(pen: PuppetPen, nail: Vector2, swing: float) -> void:
	var hung := func(x: float, y: float) -> Vector2: return nail + Vector2(x, y).rotated(swing)
	var iron := _color("iron")
	_layer(pen)
	_rod(pen, nail, hung.call(0, -6), 0.9, iron, false)
	_layer(pen)
	_disc(pen, hung.call(0, -16), Vector2(7.6, 8.6), _color("glass"), false, true, -swing)
	_limb(pen, hung.call(0, -20), hung.call(0, -16), hung.call(_wave(2) * 1.4, -9.5 + _wave(3)), 3.6, 0.6, _color("flame"), false, false)
	_spot(pen, hung.call(0, -19.5), Vector2(1.9, 2.4), _color("core"))
	_mark(pen, hung.call(-4.8, -12), hung.call(-6, -16), hung.call(-4.6, -20), 0.8, Color.WHITE)
	_layer(pen)
	_rod(pen, hung.call(-5, -25), hung.call(5, -25), 2.0, iron)
	_layer(pen)
	_limb(pen, hung.call(0, -8), hung.call(0, -6), hung.call(0, -4.5), 5.6, 2.2, iron)
	pen.glow(Vector2(nail.x, 16 - nail.y), Vector2(24, 24), Color(_color("glass"), 0.4 + 0.06 * _wave(2)))


# --- 2. The mine ------------------------------------------------------------

func _mine_frame(pen: PuppetPen) -> void:
	var wood := _color("wood")
	for way: float in [-1.0, 1.0]:
		pen.contact(Vector2(way * 41, 0), Vector2(12, 5))
		_layer(pen)
		_rod(pen, Vector2(way * 37, 54), Vector2(way * 20, 78), 3.4, _color("dark"))
		_layer(pen)
		_box(pen, Vector2(way * 41 - 6.5, 0), Vector2(way * 41 + 6.5, 82), 3.0, wood)
		_mark(pen, Vector2(way * 41 - 2, 16), Vector2(way * 41 - 4, 24), Vector2(way * 41 - 2, 34), 0.9, _color("dark"))
		_rubble(pen, way * 40, 0, 7.0)
	_layer(pen)
	_box(pen, Vector2(-51, 78), Vector2(51, 93), 4.0, wood, false)
	_box(pen, Vector2(-50, 78), Vector2(50, 82), 2.0, _dim(wood), false, false)
	_mark(pen, Vector2(-24, 88), Vector2(-12, 86), Vector2(-2, 88), 0.9, _color("dark"))
	_mark(pen, Vector2(12, 87), Vector2(20, 89), Vector2(27, 87), 0.9, _color("dark"))
	for x: float in [-41, 41]:
		for y: float in [84, 89]:
			_spot(pen, Vector2(x, y), Vector2(1.5, 1.5), PuppetPen.INK)
	_hanging_lantern(pen, Vector2(0, 79), 0.2 * _wave())


func _mine_cart(pen: PuppetPen) -> void:
	pen.contact(Vector2(0, -13), Vector2(37, 16))
	var iron := _color("iron")
	for stone: Array in [[-13, 30, 12.0], [12, 31, 12.5], [-1, 36, 13.0]]:
		_layer(pen)
		_stone(pen, stone[0], stone[1], stone[2], stone[2] * 1.5)
	for place: Vector2 in [Vector2(-15, 42), Vector2(3, 50), Vector2(15, 41)]:
		_layer(pen)
		_disc(pen, place, Vector2(3.6, 3.0), _color("ore"))
		_spot(pen, place + Vector2(-1, 1), Vector2(1.2, 0.8), Color.WHITE)
	_layer(pen)
	_tapered(pen, 0, 9, 36, 21, 28, 3.5, iron)
	for x: float in [-9, 9]:
		_mark(pen, Vector2(x * 1.15, 31), Vector2(x * 1.05, 20), Vector2(x, 11), 1.5, _color("dark"))
	_layer(pen)
	_box(pen, Vector2(-31, 32), Vector2(31, 39), 3.4, _color("light"))
	for x: float in [-23, -8, 8, 23]:
		_spot(pen, Vector2(x, 35.5), Vector2(1.4, 1.4), _color("dark"))
	for x: float in [-15, 15]:
		_layer(pen)
		_disc(pen, Vector2(x, 7), Vector2(8, 8), _color("dark"))
		_spot(pen, Vector2(x, 7), Vector2(3.4, 3.4), _color("light"))


## The canary keeps singing. When it stops, run.
func _canary_cage(pen: PuppetPen) -> void:
	pen.contact(Vector2.ZERO, Vector2(10, 4.5))
	var wood := _color("wood")
	_layer(pen)
	_rod(pen, Vector2(3, 46), Vector2(12, 57), 1.8, wood)
	_layer(pen)
	_rod(pen, Vector2(0, 2), Vector2(0, 61), 3.0, wood)
	_layer(pen)
	_rod(pen, Vector2(-3, 58), Vector2(20, 58), 2.6, wood)
	var x := 17.0
	var hop := absf(_wave()) * 2.0
	_layer(pen)
	_rod(pen, Vector2(x, 57), Vector2(x, 50), 0.9, _color("brass"), false)
	_layer(pen)
	_limb(pen, Vector2(x, 24), Vector2(x, 30), Vector2(x, 39), 9.5, 9.5, _color("back"), false)
	_wire(pen, Vector2(x, 17), Vector2(x, 38), Vector2(x, 49), 0.55, _color("brass"))
	# The bird: a ball with a tail, a beak and an eye.
	var bird := Vector2(x, 27.5 + hop)
	_layer(pen)
	_limb(pen, bird, bird + Vector2(5, -1), bird + Vector2(7.5, -4), 2.4, 1.2, _color("bird"), false)
	_disc(pen, bird, Vector2(5.2, 5.0), _color("bird"))
	_disc(pen, bird + Vector2(-2, 5), Vector2(3.9, 3.7), _color("bird"), false)
	_limb(pen, bird + Vector2(-5.4, 4.6), bird + Vector2(-6.4, 4.4), bird + Vector2(-7.6, 4), 1.4, 0.4, _color("beak"), false, false)
	_spot(pen, bird + Vector2(-3, 5.8), Vector2(0.9, 1.1), PuppetPen.INK)
	_layer(pen)
	for bar: float in [-6.6, 6.6]:
		_wire(pen, Vector2(x + bar, 17), Vector2(x + bar * 1.45, 38), Vector2(x + bar * 0.15, 49), 0.55, _color("brass"))
	_layer(pen)
	_rod(pen, Vector2(x - 8.5, 16), Vector2(x + 8.5, 16), 2.2, _color("brass"))


## A crack that breathes out firedamp.
func _gas_vent(pen: PuppetPen) -> void:
	pen.contact(Vector2.ZERO, Vector2(19, 7))
	_layer(pen)
	_disc(pen, Vector2(0, 5), Vector2(15.5, 7), _color("color"))
	_disc(pen, Vector2(0, 7), Vector2(13, 5), _color("light"), false, false)
	_spot(pen, Vector2(0, 7), Vector2(9, 3.4), PuppetPen.INK)
	_spot(pen, Vector2(0, 6), Vector2(6.5, 2.0), _color("dark"))
	_layer(pen)
	for i in 4:
		var age := fmod(_phase + i / 4.0, 1.0)
		var puff := (3.5 + 6.5 * age) * (1.0 - maxf(0.0, age - 0.7) * 3.0)
		var at := Vector2(sin(age * 5.0 + i * 2.4) * 5.5, 8 + age * 34)
		_spot(pen, at, Vector2(puff + 1.2, puff * 0.92 + 1.2), Color(_color("dark"), 0.85))
		_spot(pen, at, Vector2(puff, puff * 0.92), _color("gas"))
		_spot(pen, at + Vector2(-puff, puff) * 0.32, Vector2(puff, puff * 0.7) * 0.36, _color("shine"))
	for x: float in [-12, 11]:
		_layer(pen)
		_stone(pen, x, -2, 5.5, 8.0)
	pen.glow(Vector2(0, -22), Vector2(22, 26), Color(_color("gas"), 0.25))


# --- 3. The scriptorium -----------------------------------------------------

func _bookshelf(pen: PuppetPen) -> void:
	pen.contact(Vector2(0, -12), Vector2(54, 18))
	var wood := _color("wood")
	_layer(pen)
	_box(pen, Vector2(-46, 0), Vector2(46, 104), 3.0, wood)
	_box(pen, Vector2(-40, 8), Vector2(40, 97), 2.0, _color("back"), false, false)
	var covers: Array[Color] = [_color("red"), _color("blue"), _color("gold"), _color("green"), _color("page")]
	for shelf in 4:
		var low := 10.0 + shelf * 22.5
		var x := -38.0
		var i := 0
		while x < 31.0:
			var thick := _random.randf_range(6.5, 10.0)
			var tall := _random.randf_range(13.5, 17.5)
			var cover := covers[(i * 2 + shelf * 3) % covers.size()]
			i += 1
			if (i + shelf * 2) % 7 == 4:  # a gap, and the next one leans on the others
				_slab(pen, Vector2(x + 7, low), Vector2(x + 1, low + 14), Vector2(x + 6, low + 16), 1.0, cover, false)
				x += 14.0
				continue
			_box(pen, Vector2(x, low), Vector2(x + thick - 1.4, low + tall), 1.2, cover, false, false)
			if i % 2 == 0:
				_mark(pen, Vector2(x + 1, low + tall - 4), Vector2(x + thick / 2, low + tall - 4), Vector2(x + thick - 2.4, low + tall - 4), 1.0, _dim(cover))
			x += thick
		_box(pen, Vector2(-41, low - 4), Vector2(41, low), 1.0, _color("light"), false, false)
	_layer(pen)
	_box(pen, Vector2(-50, 100), Vector2(50, 110), 4.0, wood)
	_box(pen, Vector2(-49, 105), Vector2(49, 110), 2.5, _color("light"), false, false)
	_layer(pen)
	_box(pen, Vector2(-49, -1), Vector2(49, 6), 3.0, wood)


func _lectern(pen: PuppetPen) -> void:
	pen.contact(Vector2.ZERO, Vector2(15, 6))
	var wood := _color("wood")
	_layer(pen)
	_box(pen, Vector2(-11, -2), Vector2(11, 5), 3.0, wood)
	_layer(pen)
	_box(pen, Vector2(-3.8, 4), Vector2(3.8, 33), 2.0, wood)
	_layer(pen)
	_box(pen, Vector2(-17, 29), Vector2(17, 35), 2.5, wood)
	_layer(pen)
	for way: float in [-1.0, 1.0]:
		_slab(pen, Vector2(way * 17, 36), Vector2(way * 14.5, 51), Vector2(0, 48), 1.5, _color("cover"))
	for way: float in [-1.0, 1.0]:
		_slab(pen, Vector2(way * 15, 38.5), Vector2(way * 13, 52), Vector2(0, 49.5), 1.5, _color("page") if way < 0 else _dim(_color("page")), false)
		for line in 3:
			var y := 40.5 + line * 3.3
			_mark(pen, Vector2(way * 12, y + 1.4), Vector2(way * 7, y + 0.6), Vector2(way * 3, y - 0.2), 0.65, _color("ink"))
	_mark(pen, Vector2(0, 50), Vector2(0, 43), Vector2(0, 36), 0.9, PuppetPen.INK)
	_layer(pen)
	_limb(pen, Vector2(5, 40), Vector2(6, 33), Vector2(4.5, 26), 1.6, 1.6, _color("ribbon"), false)


func _candelabra(pen: PuppetPen) -> void:
	pen.contact(Vector2.ZERO, Vector2(13, 5.5))
	var metal := _color("metal")
	_layer(pen)
	_limb(pen, Vector2(-10, 1), Vector2(-2, 2), Vector2(0, 9), 2.4, 2.4, metal)
	_limb(pen, Vector2(10, 1), Vector2(2, 2), Vector2(0, 9), 2.4, 2.4, metal)
	_rod(pen, Vector2(0, 5), Vector2(0, 40), 2.2, metal)
	_disc(pen, Vector2(0, 17), Vector2(4.2, 3.4), metal)
	for way: float in [-1.0, 1.0]:
		_limb(pen, Vector2(0, 28), Vector2(way * 13, 25), Vector2(way * 12.5, 37), 1.9, 1.9, metal, false)
	for x: float in [-12.5, 0.0, 12.5]:
		var low := 42.0 if x == 0.0 else 37.0
		_candle(pen, Vector2(x, low), 10.0, 2.7, x * 0.03)
		_layer(pen)
		_disc(pen, Vector2(x, low), Vector2(5, 2.2), metal)
	pen.glow(Vector2(0, -54), Vector2(30, 24), Color(_color("flame"), 0.3 + 0.05 * _wave(2)))


func _ink_cauldron(pen: PuppetPen) -> void:
	pen.contact(Vector2(0, -12), Vector2(37, 16))
	var iron := _color("iron")
	for way: float in [-1.0, 1.0]:
		_layer(pen)
		_rod(pen, Vector2(way * 15, 9), Vector2(way * 18, 2), 3.6, _color("dark"))
	_layer(pen)
	_disc(pen, Vector2(0, 23), Vector2(28, 20), iron)
	_mark(pen, Vector2(-22, 26), Vector2(-22, 16), Vector2(-14, 9), 2.0, _color("light"))
	_layer(pen)
	_disc(pen, Vector2(0, 37), Vector2(29, 11), iron)
	_disc(pen, Vector2(0, 38.5), Vector2(24.5, 8), _color("dark"), false)
	_disc(pen, Vector2(0, 37), Vector2(22.5, 6.2), _color("ink"), false, false)
	_mark(pen, Vector2(-15, 38), Vector2(-9, 41), Vector2(-1, 40.6), 1.0, _color("shine"))
	# It boils slowly, and overflows on one side.
	_layer(pen)
	_limb(pen, Vector2(14, 32), Vector2(16, 24), Vector2(16, 17 - 2.0 * _wave()), 3.0, 3.4, _color("ink"), false)
	for i in 3:
		var age := fmod(_phase + i / 3.0, 1.0)
		if age < 0.8:
			var big := 1.4 + 4.2 * age
			_layer(pen)
			_disc(pen, Vector2([-12.0, 2.0, 11.0][i], 38 + age * 3), Vector2(big, big), _color("ink"), false)
			_spot(pen, Vector2([-12.0, 2.0, 11.0][i] - big * 0.3, 38 + age * 3 + big * 0.35), Vector2(big, big) * 0.28, _color("shine"))
	_layer(pen)
	_quill(pen, Vector2(8, 38), Vector2(23, 68))


func _quill(pen: PuppetPen, tip: Vector2, end: Vector2) -> void:
	var feather := _color("feather")
	_rod(pen, tip, tip.lerp(end, 0.5), 0.9, feather, false)
	_limb(pen, tip.lerp(end, 0.38), tip.lerp(end, 0.8) + Vector2(4, -1), end, 1.6, 3.6, feather)
	_mark(pen, tip.lerp(end, 0.35), tip.lerp(end, 0.7) + Vector2(1, 0), end, 0.6, _color("dark"))


func _map_table(pen: PuppetPen) -> void:
	pen.contact(Vector2(0, -14), Vector2(54, 19))
	var wood := _color("wood")
	for x: float in [-39, 39]:
		_layer(pen)
		_box(pen, Vector2(x - 5, 0), Vector2(x + 5, 22), 2.5, _color("dark"))
	_layer(pen)
	_block(pen, Vector2(-48, 15), Vector2(48, 24), 36.0, wood, _color("light"), 4.0)
	# The chart: islands that somebody is rubbing out.
	_layer(pen)
	_slab(pen, Vector2(-39, 27), Vector2(-35, 57), Vector2(33, 57), 2.0, _color("page"))
	for island: Array in [[-23, 47, 7, 4.5, 0.3], [-10, 36, 5, 3, -0.3], [11, 48, 8, 4.5, -0.2]]:
		_disc(pen, Vector2(island[0], island[1]), Vector2(island[2], island[3]), _color("land"), false, false, island[4])
	_spot(pen, Vector2(20, 35), Vector2(6, 3.6), _dim(_color("page")), 0.2)
	for i in 6:
		var step := Vector2(-20, 43).bezier_interpolate(Vector2(-14, 34), Vector2(4, 36), Vector2(11, 45), i / 5.0)
		_spot(pen, step, Vector2(1.2, 1.0), _color("route"))
	for way: float in [-1.0, 1.0]:
		_mark(pen, Vector2(20 - 2.6 * way, 37.6), Vector2(20, 35), Vector2(20 + 2.6 * way, 32.4), 1.0, _color("route"))
	_layer(pen)
	_rod(pen, Vector2(-36, 28), Vector2(-32, 56), 2.6, _color("page"))
	_layer(pen)
	_quill(pen, Vector2(38, 38), Vector2(45, 68))
	_layer(pen)
	_box(pen, Vector2(33, 30), Vector2(43, 40), 3.0, _color("ink"))


# --- 4. The whale -----------------------------------------------------------

func _whale_rib(pen: PuppetPen) -> void:
	pen.contact(Vector2.ZERO, Vector2(20, 7))
	var bone := _color("bone")
	_layer(pen)
	_long_limb(pen, Vector2(0, 6), Vector2(-9, 66), Vector2(17, 106), 9.5, 7.2, bone)
	_long_limb(pen, Vector2(17, 106), Vector2(34, 132), Vector2(61, 134), 7.2, 2.2, bone)
	_mark(pen, Vector2(-5, 30), Vector2(-7, 62), Vector2(6, 92), 1.5, _color("light"))
	_mark(pen, Vector2(5, 48), Vector2(1, 50), Vector2(-1, 46), 0.9, _color("dark"))
	_mark(pen, Vector2(12, 86), Vector2(7, 86), Vector2(5, 82), 0.9, _color("dark"))
	_layer(pen)
	for lump: Array in [[-9, 5, 8.5, 6.5], [10, 4.5, 8.0, 6.0], [0, 4, 10.0, 7.0]]:
		_disc(pen, Vector2(lump[0], lump[1]), Vector2(lump[2], lump[3]), _color("flesh"))
	_spot(pen, Vector2(-9, 8), Vector2(3, 1.5), _color("shine"), -0.3)


func _acid_pustule(pen: PuppetPen) -> void:
	pen.contact(Vector2.ZERO, Vector2(18, 6))
	var swell := 0.5 + 0.5 * _wave()
	_layer(pen)
	_disc(pen, Vector2(0, 4), Vector2(16, 7), _color("flesh"))
	_spot(pen, Vector2(-9, 6), Vector2(3, 1.4), _color("light"), -0.3)
	_layer(pen)
	_disc(pen, Vector2(0, 11), Vector2(10.5 + swell, 9 + 2.0 * swell), _color("acid"))
	_spot(pen, Vector2(-3.6, 15 + swell), Vector2(3.0, 2.0), _color("shine"), -0.5)
	for i in 2:
		var age := fmod(_phase + i * 0.5, 1.0)
		_spot(pen, Vector2(3.5 - i * 5, 6 + age * 9), Vector2(1.4, 1.4) * sin(PI * age), _color("shine"))
	_layer(pen)
	_disc(pen, Vector2(13, 5), Vector2(4.2, 4.0 + swell), _color("acid"))
	_spot(pen, Vector2(11.8, 7), Vector2(1.1, 0.9), _color("shine"))
	pen.glow(Vector2(0, -11), Vector2(24, 20), Color(_color("acid"), 0.2 + 0.12 * swell))


func _bone_pile(pen: PuppetPen) -> void:
	pen.contact(Vector2.ZERO, Vector2(33, 9))
	var bone := _color("bone")
	_bone(pen, Vector2(-8, 9), Vector2(24, 24), 3.4, _dim(bone))
	_bone(pen, Vector2(8, 9), Vector2(-24, 23), 3.4, _dim(bone))
	_bone(pen, Vector2(-26, 5), Vector2(-4, 15), 3.6, bone)
	_bone(pen, Vector2(27, 7), Vector2(2, 14), 3.6, bone)
	_skull(pen, Vector2(0, 23), 10.5, bone, -0.12)
	_bone(pen, Vector2(-17, 1), Vector2(17, 5), 3.8, bone)


# --- 5. The crypt -----------------------------------------------------------

func _sarcophagus(pen: PuppetPen) -> void:
	pen.contact(Vector2(0, -36), Vector2(42, 44))
	_layer(pen)
	_block(pen, Vector2(-29, 0), Vector2(29, 18), 70.0, _color("color"), _color("dark"))
	for x: float in [-18, 0, 18]:
		_box(pen, Vector2(x - 6, 3), Vector2(x + 6, 14), 4.0, _color("dark"), false, false)
	# The lid is not quite closed.
	_layer(pen)
	_slab(pen, Vector2(-31, 17), Vector2(-27, 90), Vector2(34, 90), 4.0, _dim(_color("color")))
	_layer(pen)
	_slab(pen, Vector2(-31, 22), Vector2(-27, 95), Vector2(34, 95), 4.0, _color("light"))
	_slab(pen, Vector2(-26, 27), Vector2(-22.5, 90), Vector2(29, 90), 4.0, _color("color"), false)
	# Whoever sleeps in it, in stone.
	_layer(pen)
	_box(pen, Vector2(-11, 70), Vector2(16, 86), 5.0, _color("light"), false)
	_layer(pen)
	_limb(pen, Vector2(1, 62), Vector2(0, 50), Vector2(-1, 38), 12.5, 8.0, _color("light"))
	_layer(pen)
	_disc(pen, Vector2(2.5, 74), Vector2(9.5, 9), _color("light"))
	for way: float in [-1.0, 1.0]:
		_mark(pen, Vector2(2.5 + way * 6, 75), Vector2(2.5 + way * 4, 72.6), Vector2(2.5 + way * 2, 75), 0.9, PuppetPen.INK)
	_layer(pen)
	_rod(pen, Vector2(0, 32), Vector2(1, 58), 1.7, _color("sword"))
	_rod(pen, Vector2(-5, 53), Vector2(7, 53), 1.7, _color("sword"))
	_layer(pen)
	_disc(pen, Vector2(1, 58), Vector2(5, 3.6), _color("light"))


func _skull_pile(pen: PuppetPen) -> void:
	pen.contact(Vector2.ZERO, Vector2(20, 7))
	var bone := _color("bone")
	_skull(pen, Vector2(-5.5, 17), 6.6, _dim(bone), 0.12)
	_skull(pen, Vector2(6.5, 17.5), 6.6, _dim(bone), -0.12)
	_skull(pen, Vector2(1, 26), 6.6, bone, 0.1)
	_skull(pen, Vector2(-12, 7), 6.8, bone, 0.15)
	_skull(pen, Vector2(12.5, 7), 6.8, bone, -0.2)
	_skull(pen, Vector2(0, 6), 7.4, bone)


## The fire looks at you.
func _ghost_brazier(pen: PuppetPen) -> void:
	pen.contact(Vector2.ZERO, Vector2(14, 6))
	var iron := _color("iron")
	_layer(pen)
	for x: float in [-1.0, 0.0, 1.0]:
		_limb(pen, Vector2(x * 6, 23), Vector2(x * 6, 10), Vector2(x * 11, 1 - 2 * (1 - absf(x))), 2.0, 2.2, iron, false)
	var fire := _color("flame")
	var sway := _wave()
	_layer(pen)
	_limb(pen, Vector2(-6, 34), Vector2(-9, 42), Vector2(-10 + sway * 1.5, 49 + 2 * _wave(2)), 5.5, 0.5, fire, false)
	_limb(pen, Vector2(6, 34), Vector2(9, 41), Vector2(10 + sway * 1.5, 47 - 2 * _wave(2)), 5.5, 0.5, fire, false)
	_limb(pen, Vector2(0, 36), Vector2(-3 * sway, 50), Vector2(3.5 * sway, 62 + 2 * _wave(2, 0.2)), 9.5, 0.5, fire, false)
	_limb(pen, Vector2(0, 33), Vector2(-2 * sway, 42), Vector2(2 * sway, 51), 7.0, 0.5, _color("core"), false, false)
	for way: float in [-1.0, 1.0]:
		_spot(pen, Vector2(way * 3.3 + sway * 0.6, 38.5), Vector2(1.7, 2.4 if _phase < 0.9 else 0.5), PuppetPen.INK)
	_layer(pen)
	_limb(pen, Vector2(-10, 27), Vector2(0, 17), Vector2(10, 27), 4.0, 4.0, iron)
	_layer(pen)
	_rod(pen, Vector2(-13, 29), Vector2(13, 29), 2.5, _color("light"))
	pen.glow(Vector2(0, -42), Vector2(32, 32), Color(fire, 0.36 + 0.06 * _wave(2)))


func _bone_column(pen: PuppetPen) -> void:
	pen.contact(Vector2(0, -13), Vector2(38, 18))
	_layer(pen)
	_box(pen, Vector2(-20, 12), Vector2(20, 116), 3.0, _color("color"))
	_box(pen, Vector2(-16.5, 18), Vector2(16.5, 106), 3.0, _color("dark"), false, false)
	_column_ends(pen, 126)
	for row in 5:
		for way: float in [-1.0, 1.0]:
			_skull(pen, Vector2(way * 8.3, 34 + row * 16.5), 7.8, _color("bone"), way * 0.08 * (row % 3 - 1))


# --- 6. The clock -----------------------------------------------------------

## A tick and a rest: how many teeth it has moved on, with a little rebound.
func _ticks() -> float:
	var beat := _phase * 2.0
	return floorf(beat) + clampf(spring(fmod(beat, 1.0) * 2.0), 0.0, 1.2)


func _wheel(pen: PuppetPen, at: Vector2, radius: float, tooth: float, teeth: int, turn: float, color: Color) -> void:
	_layer(pen)
	for i in teeth:
		var way := Vector2.from_angle(turn + i * TAU / teeth)
		var side := way.orthogonal() * tooth
		var tip := at + way * (radius + tooth * 1.5)
		_slab(pen, at + way * radius * 0.8 - side * 1.2, tip - side * 0.8, tip + side * 0.8, tooth * 0.3, color)
	_disc(pen, at, Vector2(radius, radius), color)


func _great_gear(pen: PuppetPen) -> void:
	pen.contact(Vector2(0, -13), Vector2(52, 18))
	var metal := _color("metal")
	var center := Vector2(-3, 52)
	var turn := _ticks() * TAU / 10.0
	_layer(pen)
	_rod(pen, Vector2(-34, 10), Vector2(-3, 52), 4.5, _color("dark"))
	_rod(pen, Vector2(28, 10), Vector2(-3, 52), 4.5, _color("dark"))
	_wheel(pen, center, 35.0, 5.6, 10, turn, metal)
	_disc(pen, center, Vector2(28.5, 28.5), _color("light"), false, false)
	_disc(pen, center, Vector2(26, 26), metal, false, false)
	for i in 5:
		var way := Vector2.from_angle(turn + (i + 0.5) * TAU / 5.0)
		_disc(pen, center + way * 17.5, Vector2(6.4, 6.4), PuppetPen.INK, false, false)
	_layer(pen)
	_disc(pen, center, Vector2(9, 9), _color("copper"))
	_spot(pen, center + Vector2(-2.5, 3), Vector2(3, 2), _color("shine"), -0.5)
	_wheel(pen, Vector2(38, 22), 10.0, 3.6, 6, -_ticks() * TAU / 6.0 + 0.4, _color("copper"))
	_spot(pen, Vector2(38, 22), Vector2(3.4, 3.4), PuppetPen.INK)
	_layer(pen)
	_block(pen, Vector2(-48, 0), Vector2(48, 9), 6.0, _color("dark"), metal)
	for x: float in [-38, -13, 13, 38]:
		_spot(pen, Vector2(x, 5), Vector2(1.8, 1.8), _color("light"))


func _pendulum(pen: PuppetPen) -> void:
	pen.contact(Vector2.ZERO, Vector2(12, 5))
	var metal := _color("metal")
	var pivot := Vector2(0, 114)
	for way: float in [-1.0, 1.0]:
		pen.contact(Vector2(way * 26, 0), Vector2(8, 4))
		_layer(pen)
		_rod(pen, Vector2(way * 26, 3), Vector2(way * 7, 114), 3.0, _color("dark"))
	_layer(pen)
	_rod(pen, Vector2(-14, 56), Vector2(14, 56), 2.0, _color("dark"))
	var hang := Vector2(0, -1).rotated(0.3 * _wave())
	var bob := pivot + hang * 88.0
	_layer(pen)
	_rod(pen, pivot, bob, 2.0, _color("light"))
	_layer(pen)
	_disc(pen, bob, Vector2(14, 14), metal)
	_spot(pen, bob, Vector2(9, 9), _color("light"))
	_spot(pen, bob, Vector2(7, 7), metal)
	_spot(pen, bob + Vector2(-6, 7), Vector2(3.4, 2.2), _color("shine"), -0.7)
	_layer(pen)
	_box(pen, Vector2(-17, 110), Vector2(17, 121), 4.0, metal)
	_layer(pen)
	_disc(pen, pivot, Vector2(4.5, 4.5), _color("copper"))


func _brass_column(pen: PuppetPen) -> void:
	pen.contact(Vector2(0, -13), Vector2(38, 18))
	_layer(pen)
	_rod(pen, Vector2(22, 18), Vector2(22, 112), 3.0, _color("copper"))
	_layer(pen)
	_box(pen, Vector2(-17, 14), Vector2(17, 116), 4.0, _color("color"))
	_mark(pen, Vector2(-11.5, 28), Vector2(-11.5, 60), Vector2(-11.5, 104), 1.6, _color("light"))
	for i in 5:
		var y := 24.0 + i * 17.0
		_limb(pen, Vector2(-16, y), Vector2(0, y - 1), Vector2(16, y + 11), 2.6, 2.6, _color("copper"), false, false)
	_layer(pen)
	_disc(pen, Vector2(0, 66), Vector2(12, 12), _color("light"))
	_disc(pen, Vector2(0, 66), Vector2(8.8, 8.8), _color("dial"), false, false)
	for i in 4:
		var way := Vector2.from_angle(i * PI / 2.0)
		_mark(pen, Vector2(0, 66) + way * 6, Vector2(0, 66) + way * 7, Vector2(0, 66) + way * 8, 0.9, PuppetPen.INK)
	_mark(pen, Vector2(0, 66), Vector2(1, 69), Vector2(3, 72), 1.1, _color("copper"))
	_mark(pen, Vector2(0, 66), Vector2(-2, 66), Vector2(-4, 65), 1.1, PuppetPen.INK)
	_column_ends(pen, 126)


func _bronze_bell(pen: PuppetPen) -> void:
	pen.contact(Vector2(0, -8), Vector2(36, 13))
	var bronze := _color("metal")
	for way: float in [-1.0, 1.0]:
		_layer(pen)
		_box(pen, Vector2(way * 26 - 4.5, 0), Vector2(way * 26 + 4.5, 84), 2.5, _color("wood"))
	_layer(pen)
	_disc(pen, Vector2(0, 16), Vector2(4.5, 5), _color("dark"))
	_layer(pen)
	_limb(pen, Vector2(0, 62), Vector2(0, 50), Vector2(0, 36), 11.0, 15.0, bronze)
	_tapered(pen, 0, 22, 36, 20, 14.5, 3.0, bronze)
	_mark(pen, Vector2(-7, 64), Vector2(-9.5, 50), Vector2(-11, 36), 1.9, _color("light"))
	_mark(pen, Vector2(-13, 40), Vector2(0, 37), Vector2(13, 40), 1.3, _color("dark"))
	_layer(pen)
	_rod(pen, Vector2(-19, 22), Vector2(19, 22), 3.4, bronze)
	_layer(pen)
	_box(pen, Vector2(-5, 70), Vector2(5, 80), 2.5, _color("dark"))
	_layer(pen)
	_box(pen, Vector2(-33, 78), Vector2(33, 89), 4.0, _color("wood"))
	_mark(pen, Vector2(-22, 84), Vector2(-10, 82), Vector2(2, 84), 0.9, _color("grain"))


# --- 7. The cathedral -------------------------------------------------------

func _pew(pen: PuppetPen) -> void:
	pen.contact(Vector2(0, -10), Vector2(54, 15))
	var wood := _color("wood")
	_layer(pen)
	_box(pen, Vector2(-43, 8), Vector2(43, 42), 3.0, wood, false)
	for x: float in [-28, 0, 28]:
		_box(pen, Vector2(x - 11, 23), Vector2(x + 11, 36), 3.0, _color("dark"), false, false)
	_layer(pen)
	_box(pen, Vector2(-45, 39), Vector2(45, 45), 3.0, _color("light"), false)
	_layer(pen)
	_block(pen, Vector2(-43, 3), Vector2(43, 11), 8.0, wood, _color("light"))
	for way: float in [-1.0, 1.0]:
		_layer(pen)
		_box(pen, Vector2(way * 45 - 4.5, 0), Vector2(way * 45 + 4.5, 40), 3.5, wood)
		_disc(pen, Vector2(way * 45, 43), Vector2(6, 6), wood)
		_spot(pen, Vector2(way * 45, 43), Vector2(2.4, 2.4), _color("dark"))


func _high_altar(pen: PuppetPen) -> void:
	pen.contact(Vector2(0, -14), Vector2(56, 20))
	_layer(pen)
	_block(pen, Vector2(-49, 0), Vector2(49, 7), 7.0, _color("color"), _color("light"))
	_layer(pen)
	_block(pen, Vector2(-39, 11), Vector2(39, 38), 15.0, _color("color"), _color("light"))
	for way: float in [-1.0, 1.0]:
		_box(pen, Vector2(way * 28 - 6, 17), Vector2(way * 28 + 6, 33), 5.0, _color("dark"), false, false)
	_layer(pen)
	_box(pen, Vector2(-16, 14), Vector2(16, 53), 2.0, _color("cloth"), false)
	_box(pen, Vector2(-16, 14), Vector2(16, 38), 2.0, _dim(_color("cloth")), false, false)
	_box(pen, Vector2(-16, 14), Vector2(16, 18.5), 1.5, _color("gold"), false, false)
	_layer(pen)
	_box(pen, Vector2(-8, 46), Vector2(8, 52), 2.0, _color("gold"))
	_rod(pen, Vector2(0, 50), Vector2(0, 92), 2.9, _color("gold"))
	_rod(pen, Vector2(-11, 79), Vector2(11, 79), 2.9, _color("gold"))
	_layer(pen)
	_disc(pen, Vector2(0, 79), Vector2(4, 4), _color("cloth"))
	for x: float in [-33, -21, 21, 33]:
		_candle(pen, Vector2(x, 46), 16.0 if absf(x) > 30 else 12.0, 3.0, x * 0.037)
	pen.glow(Vector2(0, -68), Vector2(52, 28), Color(_color("flame"), 0.22 + 0.04 * _wave(2)))


func _candle_rack(pen: PuppetPen) -> void:
	pen.contact(Vector2.ZERO, Vector2(33, 7))
	var iron := _color("iron")
	for x: float in [-23, 23]:
		_layer(pen)
		_rod(pen, Vector2(x, 2), Vector2(x, 24), 2.2, iron)
	_layer(pen)
	_rod(pen, Vector2(-25, 25), Vector2(25, 25), 2.4, iron)
	for i in 5:
		_candle(pen, Vector2(-22 + i * 11, 27), [8.0, 10.0, 7.0, 11.0, 8.0][i], 2.8, i * 0.29)
	_layer(pen)
	_rod(pen, Vector2(-28, 14), Vector2(28, 14), 2.4, iron)
	for i in 4:
		_candle(pen, Vector2(-16.5 + i * 11, 15), [7.0, 6.0, 8.0, 6.0][i], 3.0, 0.15 + i * 0.37)
	pen.glow(Vector2(0, -34), Vector2(40, 26), Color(_color("flame"), 0.3 + 0.05 * _wave(2)))


func _marble_column(pen: PuppetPen) -> void:
	pen.contact(Vector2(0, -13), Vector2(38, 18))
	_layer(pen)
	_box(pen, Vector2(-17, 14), Vector2(17, 116), 4.0, _color("color"))
	for x: float in [-9.5, -1, 7]:
		_mark(pen, Vector2(x, 28), Vector2(x, 60), Vector2(x, 102), 1.7, _color("dark"))
	_column_ends(pen, 126)
	for way: float in [-1.0, 1.0]:  # the scrolls of the capital
		_layer(pen)
		_disc(pen, Vector2(way * 21, 109), Vector2(6.5, 6.5), _color("color"))
		_spot(pen, Vector2(way * 21, 109), Vector2(2.4, 2.4), _color("dark"))


## He has forgotten his sin, and the stone, his face.
func _bishop_statue(pen: PuppetPen) -> void:
	pen.contact(Vector2(0, -13), Vector2(38, 18))
	var stone := _color("color")
	_layer(pen)
	_block(pen, Vector2(-28, 0), Vector2(28, 20), 11.0, stone, _color("light"))
	_mark(pen, Vector2(12, 17), Vector2(9, 11), Vector2(13, 5), 1.0, _color("dark"))
	_mark(pen, Vector2(10, 11), Vector2(7, 9), Vector2(5, 10), 0.8, _color("dark"))
	# The crook, behind the hand.
	_layer(pen)
	_rod(pen, Vector2(22, 27), Vector2(22, 100), 2.2, _color("gold"))
	_limb(pen, Vector2(22, 100), Vector2(23, 116), Vector2(12, 113), 2.2, 2.2, _color("gold"))
	_limb(pen, Vector2(12, 113), Vector2(8, 106), Vector2(15, 104), 2.2, 1.8, _color("gold"), false)
	_layer(pen)
	_limb(pen, Vector2(0, 68), Vector2(0, 50), Vector2(0, 38), 13.0, 16.5, stone)
	_tapered(pen, 0, 25, 40, 21, 16, 3.0, stone)
	_box(pen, Vector2(-4, 26), Vector2(4, 68), 2.0, _color("light"), false, false)
	for y: float in [36, 50]:
		_mark(pen, Vector2(-2.5, y), Vector2(0, y), Vector2(2.5, y), 1.0, _color("dark"))
		_mark(pen, Vector2(0, y - 3), Vector2(0, y), Vector2(0, y + 3), 1.0, _color("dark"))
	for way: float in [-1.0, 1.0]:
		_layer(pen)
		_limb(pen, Vector2(way * 12, 72), Vector2(way * 21, 62), Vector2(20 if way > 0 else -8, 58), 5.0, 4.4, stone)
	# A face worn smooth, and the mitre.
	_layer(pen)
	_disc(pen, Vector2(0, 85), Vector2(11.5, 10.5), stone)
	for way: float in [-1.0, 1.0]:
		_spot(pen, Vector2(way * 4.2, 83), Vector2(2.4, 2.8), _color("dark"))
	_mark(pen, Vector2(-9, 86), Vector2(-6, 79), Vector2(-8, 75), 0.8, _color("dark"))
	_layer(pen)
	_tapered(pen, 0, 90, 105, 10, 13, 1.5, stone, false)
	for way: float in [-1.0, 1.0]:
		_limb(pen, Vector2(way * 5.5, 104), Vector2(way * 5.5, 113), Vector2(0, 124), 7.5, 1.5, stone, way > 0)
	_box(pen, Vector2(-2, 92), Vector2(2, 120), 1.5, _color("gold"), false, false)
	_box(pen, Vector2(-10.5, 91), Vector2(10.5, 95.5), 1.5, _color("gold"), false, false)


# --- 8. The Veil ------------------------------------------------------------

## A crystal from [param foot] to [param tip].
func _spike(pen: PuppetPen, foot: Vector2, tip: Vector2, thick: float, color: Color) -> void:
	var waist := foot.lerp(tip, 0.66)
	_limb(pen, foot, foot.lerp(waist, 0.5), waist, thick * 0.75, thick, color)
	_limb(pen, waist, waist.lerp(tip, 0.5), tip, thick, 0.3, color)
	var left := Vector2(-thick * 0.4, 0)
	_limb(pen, foot + left, foot.lerp(waist, 0.5) + left, waist.lerp(tip, 0.45) + left * 0.6, thick * 0.12, thick * 0.17, _color("gleam"), false, false)


func _veil_crystal(pen: PuppetPen) -> void:
	pen.contact(Vector2(0, -12), Vector2(36, 15))
	var pulse := 0.5 + 0.5 * _wave()
	var color := _color("crystal").lerp(_color("gleam"), 0.28 * pulse)
	for spike: Array in [[-10, 8, -21, 50, 6.0], [10, 8, 23, 56, 6.5], [0, 6, 1, 90, 10.0], [-15, 4, -28, 29, 5.0], [15, 4, 28, 30, 5.0], [-6, 3, -10, 34, 5.5], [8, 3, 11, 27, 5.0]]:
		_layer(pen)
		_spike(pen, Vector2(spike[0], spike[1]), Vector2(spike[2], spike[3]), spike[4], color)
	for x: float in [-21, -7, 8, 22]:
		_layer(pen)
		_stone(pen, x, -2, 8.0, 11.0 - absf(x) * 0.12)
	for i in 3:  # splinters that float around
		var at := Vector2([-24.0, 24.0, -13.0][i], [66.0, 74.0, 84.0][i] + 3.0 * _wave(1, i / 3.0))
		_layer(pen)
		for tip: float in [-5.0, 6.0]:
			_limb(pen, at, at + Vector2(0, tip / 2.0), at + Vector2(0, tip), 2.5, 0.3, _color("gleam"), false)
	pen.glow(Vector2(0, -42), Vector2(46, 54), Color(_color("glow"), 0.26 + 0.16 * pulse))


## Two halves of two worlds, sewn together. It beats twice, as they all do.
func _veil_heart(pen: PuppetPen) -> void:
	var beat := maxf(exp(-pow((_phase - 0.15) * 14.0, 2)), 0.7 * exp(-pow((_phase - 0.36) * 14.0, 2)))
	var big := 1.0 + 0.09 * beat
	var center := Vector2(0, 78 + 2.0 * _wave())
	var put := func(x: float, y: float) -> Vector2: return center + Vector2(x, y) * big
	pen.contact(Vector2(0, -15), Vector2(54, 20))
	_layer(pen)
	_disc(pen, Vector2(0, 15), Vector2(46, 15), _color("rim"))
	_disc(pen, Vector2(0, 16), Vector2(40, 11.5), _color("void"), false, false)
	_disc(pen, Vector2(0, 15), Vector2(24 + 4 * beat, 6 + beat), _color("rim"), false, false)
	# The threads that hold it, and that somebody is still sewing.
	_layer(pen)
	for thread: Array in [[-38, 15, -24, 6], [-25, 8, -17, -8], [-11, 14, -7, -22], [12, 14, 7, -22], [26, 8, 17, -8], [38, 15, 24, 6]]:
		var from := Vector2(thread[0], thread[1])
		var to: Vector2 = put.call(thread[2], thread[3])
		_wire(pen, from, Vector2(to.x * 1.25, 40), to, 0.8, _color("thread"))
	for tube: Array in [[-9, 24, -17, 40, "left", 4.6], [9, 24, 12, 44, "right", 5.0]]:
		_layer(pen)
		_limb(pen, put.call(tube[0], tube[1]), put.call(tube[0], tube[3] - 6), put.call(tube[2], tube[3]), tube[5], tube[5] * 0.8, _color(tube[4]))
	_layer(pen)
	for half: Array in [[-1.0, "left"], [1.0, "right"]]:
		var way: float = half[0]
		var color := _color(half[1])
		_limb(pen, put.call(way * 13, 10), put.call(way * 13, -10), put.call(way * 1.2, -31), 16.5 * big, 2.0, color, way > 0)
		_disc(pen, put.call(way * 15, 13), Vector2(17, 16) * big, color, way > 0)
		_limb(pen, put.call(way * 5, 18), put.call(way * 6, 0), put.call(way * 2, -24), 5.0 * big, 1.5, color, false, false)
	_spot(pen, put.call(-20, 19), Vector2(5.5, 3.6) * big, _color("shine"), -0.6)
	# The seam, bright, and its stitches.
	var seam := [Vector2(1, 23), Vector2(-3, 13), Vector2(3, 4), Vector2(-3, -6), Vector2(2, -15), Vector2(0, -30)]
	for i in 5:
		var from: Vector2 = put.call(seam[i].x, seam[i].y)
		var to: Vector2 = put.call(seam[i + 1].x, seam[i + 1].y)
		_limb(pen, from, (from + to) / 2.0, to, 2.0 + beat, 2.0 + beat, _color("seam"), false, false)
	for y: float in [14, 3, -8, -19]:
		_wire(pen, put.call(-7, y - 1.5), put.call(0, y + 1), put.call(7, y + 1.5), 0.8, _color("thread"))
	pen.glow(Vector2(center.x, -center.y), Vector2(62, 58), Color(_color("glow"), 0.24 + 0.22 * beat))


## What it reflects is not what is in front.
func _veil_mirror(pen: PuppetPen) -> void:
	pen.contact(Vector2(0, -11), Vector2(34, 14))
	_layer(pen)
	_block(pen, Vector2(-26, 0), Vector2(26, 8), 8.0, _color("stone"), _color("stone").lightened(0.2))
	_layer(pen)
	_limb(pen, Vector2(-16, 12), Vector2(-10, 20), Vector2(0, 21), 3.6, 3.6, _color("gold"))
	_limb(pen, Vector2(16, 12), Vector2(10, 20), Vector2(0, 21), 3.6, 3.6, _color("gold"))
	_layer(pen)
	_disc(pen, Vector2(0, 55), Vector2(25, 36), _color("gold"))
	_disc(pen, Vector2(0, 55), Vector2(19.5, 30), _color("sky"), false)
	# The other sea, that goes up and down.
	var tide := 47.0 + 2.0 * _wave()
	_limb(pen, Vector2(-9.5, tide - 6), Vector2(0, tide - 6 + 3 * _wave(1, 0.3)), Vector2(9.5, tide - 6), 8.0, 8.0, _color("sea"), false, false)
	_spot(pen, Vector2(0, 38), Vector2(14.5, 12), _color("sea"))
	for i in 2:
		var x := 3.0 * _wave(1, i * 0.4)
		_mark(pen, Vector2(x - 8 + i * 5, 41 - i * 6), Vector2(x - 3 + i * 5, 43.5 - i * 6), Vector2(x + 3 + i * 4, 41 - i * 6), 0.9, _color("foam"))
	# Two pale eyes that are there and then are not.
	var open := clampf(sin(PI * _phase) * 4.0 - 1.4, 0.0, 1.0)
	if open > 0.05:
		for way: float in [-1.0, 1.0]:
			_spot(pen, Vector2(way * 5.5, 62), Vector2(3.0, 3.8 * open), _color("foam"))
			_spot(pen, Vector2(way * 5.5 + 0.6, 61.5), Vector2(1.3, 2.0 * open), PuppetPen.INK)
	_limb(pen, Vector2(-14, 62), Vector2(-13, 71), Vector2(-7, 78), 1.2, 1.8, Color.WHITE, false, false)
	_layer(pen)
	_disc(pen, Vector2(0, 90), Vector2(5.5, 5.5), _color("gem"))
	_spot(pen, Vector2(-1.5, 91.8), Vector2(1.7, 1.2), Color.WHITE)
	pen.glow(Vector2(0, -55), Vector2(34, 42), Color(_color("sky"), 0.2 + 0.05 * _wave(2)))


# --- Everywhere -------------------------------------------------------------

func _column_broken(pen: PuppetPen) -> void:
	pen.contact(Vector2(0, -13), Vector2(38, 17))
	_layer(pen)
	_block(pen, Vector2(-29, 0), Vector2(29, 10), 10.0, _color("color"), _color("light"))
	_layer(pen)
	# Where it broke, the inside is lighter.
	for shard: Array in [[-17, 50, -5, 57], [-6, 56, 6, 45], [5, 43, 17, 37]]:
		_slab(pen, Vector2(shard[0], 31), Vector2(shard[0], shard[1]), Vector2(shard[2], shard[3]), 1.0, _color("light"))
		_slab(pen, Vector2(shard[0], 27), Vector2(shard[0], shard[1] - 5), Vector2(shard[2], shard[3] - 5), 1.0, _color("color"), false)
	_box(pen, Vector2(-17, 14), Vector2(17, 34), 3.0, _color("color"))
	for x: float in [-8, 1, 9]:
		_mark(pen, Vector2(x, 18), Vector2(x, 26), Vector2(x, 36), 1.6, _color("dark"))
	_layer(pen)
	_disc(pen, Vector2(20, 8), Vector2(10, 9.5), _color("color"))
	_disc(pen, Vector2(18.5, 8.5), Vector2(6.8, 6.8), _color("light"), false, false)
	_layer(pen)
	_stone(pen, -22, -2, 7.0, 10.0)


func _cobweb(pen: PuppetPen) -> void:
	var thread := _color("thread")
	var corner := Vector2(-15, 31)
	var ways: Array[Vector2] = []
	for i in 5:
		ways.append(Vector2.from_angle(-i * PI / 8.0))
	_layer(pen)
	for i in 5:
		_wire(pen, corner, corner + ways[i] * 14, corner + ways[i] * [31.0, 28.0, 31.0, 27.0, 30.0][i], 0.55, thread)
	for ring: float in [10.0, 17.5, 25.0]:
		for i in 4:
			_wire(pen, corner + ways[i] * ring, corner + (ways[i] + ways[i + 1]) * ring * 0.42, corner + ways[i + 1] * ring, 0.5, thread)
	# Its owner, hanging from a thread.
	var at := Vector2(9, 8)
	_wire(pen, Vector2(8, 22), Vector2(9, 16), at, 0.4, thread)
	_layer(pen)
	for way: float in [-1.0, 1.0]:
		for y: float in [-3.5, 0.0, 3.5]:
			_limb(pen, at, at + Vector2(way * 6, y + 3), at + Vector2(way * 7, y - 1), 0.8, 0.6, PuppetPen.INK, false, false)
	_disc(pen, at, Vector2(4, 4.2), _color("spider"), true)
	for way: float in [-1.0, 1.0]:
		_spot(pen, at + Vector2(way * 1.5, -0.6), Vector2(1.3, 1.5), Color.WHITE)
		_spot(pen, at + Vector2(way * 1.4, -1.0), Vector2(0.6, 0.7), PuppetPen.INK)


func _chains(pen: PuppetPen) -> void:
	var iron := _color("iron")
	for chain: Array in [[-7.0, 5], [7.0, 7]]:
		var x: float = chain[0]
		var links: int = chain[1]
		_layer(pen)
		_box(pen, Vector2(x - 5, 58), Vector2(x + 5, 65), 2.5, _color("dark"))
		for i in links:
			_layer(pen)
			var y := 55.0 - i * 6.2
			if i % 2 == 0:
				_disc(pen, Vector2(x, y), Vector2(3.2, 4.4), iron, false)
				_spot(pen, Vector2(x, y), Vector2(1.2, 2.3), PuppetPen.INK)
			else:
				_rod(pen, Vector2(x, y + 2.4), Vector2(x, y - 2.4), 1.3, _color("light"), false)
		# An open shackle.
		var low := 55.0 - links * 6.2 - 4.0
		_layer(pen)
		_disc(pen, Vector2(x, low), Vector2(6.4, 6.4), iron)
		_spot(pen, Vector2(x, low), Vector2(3.4, 3.4), PuppetPen.INK)


## The way out: it has to be seen from the other end of the room.
func _dungeon_exit(pen: PuppetPen) -> void:
	pen.contact(Vector2.ZERO, Vector2(36, 12))
	var breath := _wave()
	_layer(pen)
	_disc(pen, Vector2(0, 1), Vector2(31, 10), _color("stone"))
	_disc(pen, Vector2(0, 3), Vector2(27, 7.5), _color("light"), false, false)
	_layer(pen)
	_disc(pen, Vector2(0, 50), Vector2(27 + breath, 45), _color("rim"), false)
	_disc(pen, Vector2(0, 50), Vector2(21.5 + breath, 38.5), _color("light"), false)
	_disc(pen, Vector2(0, 50), Vector2(17.5, 33.5), _color("heart"), false, false)
	# Arrows that go up and out.
	for i in 3:
		var age := fmod(_phase + i / 3.0, 1.0)
		var y := 24.0 + age * 48.0
		var big := clampf(minf(age, 1.0 - age) * 5.0, 0.1, 1.0)
		for way: float in [-1.0, 1.0]:
			_limb(pen, Vector2(way * 11 * big, y - 5 * big), Vector2(way * 5.5 * big, y - big), Vector2(0, y + 3 * big), 1.2 * big, 3.0 * big, _color("arrow"), false, false)
	for i in 6:  # sparks around it
		var age := fmod(_phase + i / 6.0, 1.0)
		var side := -1.0 if i % 2 == 0 else 1.0
		var spark := 2.6 * sin(PI * age)
		_layer(pen)
		_disc(pen, Vector2(side * (31 - 5 * age), 12 + age * 80 + i * 2), Vector2(spark, spark), _color("light"), false, spark > 0.8)
	pen.glow(Vector2(0, -78), Vector2(34, 108), Color(_color("rim"), 0.3))
	pen.glow(Vector2(0, -50), Vector2(72, 72), Color(_color("light"), 0.42 + 0.06 * breath))
