extends BossShape
## What the bosses of the last dungeons share: robes, skulls, mitres and boxes.
## Nobody has this shape; theirs extend it.

const BONE := Color("f3ead2")
const SOCKET := Color("33264a")
const GOLD := Color("ffc93c")


static func is_dead(p: CreaturePuppet) -> bool:
	return p.action.kind == UnitAction.Kind.DEATH


## Its own time, stopped once it falls.
static func now(p: CreaturePuppet) -> float:
	return 0.0 if is_dead(p) else p._time + p._seed


## How the whole body rocks: it breathes, or bounces from one foot to the other.
static func rock(p: CreaturePuppet) -> Vector3:
	if p.moving:
		return Vector3(sin(p._cycle()) * 1.8, absf(cos(p._cycle())) * 2.4, 0)
	return Vector3(0, 0.0 if is_dead(p) else p.breath() * 0.7, 0)


## A cone of cloth with a flat foot and a band round it.
static func robe(pen: PuppetPen, foot: Vector3, top: Vector3, wide: float, narrow: float, color: Color, hem: Color) -> void:
	pen.group(foot)
	pen.ball(foot + Vector3(0, wide * 0.42, 0), Vector3(wide, wide * 0.24, wide * 0.95), hem, false)
	pen.ball(foot + Vector3(0, wide * 0.42 + 4.0, 0), Vector3(wide * 0.985, wide * 0.24, wide * 0.94), color)
	var girth := minf(wide * 0.88, top.y * 0.58)  # a short one spreads over the floor
	var low := foot + Vector3(0, girth * 1.05, 0)
	pen.limb(low, low.lerp(top, 0.45) * Vector3(0.6, 1, 0.6), top, girth, narrow, color)


## The tips of the shoes that show under a robe.
static func shoes(p: CreaturePuppet, pen: PuppetPen, wide: float, color: Color) -> void:
	for side: float in [-1.0, 1.0]:
		var turn := p._cycle() + (PI if side > 0.0 else 0.0)
		var ahead := sin(turn) * 6.0 if p.moving else 0.0
		var up := maxf(0.0, cos(turn)) * 3.0 if p.moving else 0.0
		var at := Vector3(side * wide * 0.42, 3.2 + up, wide * 0.72 + ahead)
		pen.group(at, -wide * 0.5)
		pen.ball(at, Vector3(4.6, 3.2, 6.0), color)


## [param elbow]: how far from the straight line it bends. [param cuff]: how
## much wider the sleeve is at the hand.
static func arm(pen: PuppetPen, from: Vector3, hand: Vector3, elbow: Vector3, thick: float, sleeve: Color, skin: Color, cuff := 1.0, bias := 2.0) -> void:
	pen.group((from + hand) / 2.0, bias)
	pen.ball(hand, Vector3.ONE * thick * 1.05, skin)
	pen.limb(from, (from + hand) / 2.0 + elbow, hand.lerp(from, 0.22), thick, thick * cuff, sleeve)


## A line on the face of something round: it goes when it turns its back.
static func line_on(pen: PuppetPen, center: Vector3, a: Vector3, b: Vector3, c: Vector3, thick: float, color := PuppetPen.INK) -> void:
	if pen.depth_of(b) < 0.2 * b.length():
		return
	pen.flat_limb(pen.project(center + a), pen.project(center + b), pen.project(center + c), thick, thick, color, false, false)


## [param slant]: positive, angry; negative, worried.
static func brows(pen: PuppetPen, head: Vector3, big: float, slant: float, thick: float, color := PuppetPen.INK) -> void:
	for side: float in [-1.0, 1.0]:
		var inner := Vector3(side * big * 0.16, big * (0.58 - slant * 0.2), big * 0.84)
		var outer := Vector3(side * big * 0.66, big * (0.58 + slant * 0.16), big * 0.66)
		line_on(pen, head, inner, (inner + outer) / 2.0 + Vector3(0, big * 0.07, 0), outer, thick, color)


## A round head of bone with big eyes deep in it, and a grin.
static func skull(p: CreaturePuppet, pen: PuppetPen, head: Vector3, big: float, color := BONE, open := 0.0) -> void:
	pen.ball(head + Vector3(0, -big * (0.66 + open * 0.3), big * 0.18), Vector3(big * 0.62, big * 0.44, big * 0.6), color, false)
	pen.ball(head, Vector3(big, big * 0.92, big * 0.94), color)
	for side: float in [-1.0, 1.0]:
		var at := Vector3(side * big * 0.42, big * 0.02, big * 0.82)
		if not is_dead(p):
			pen.on_surface(head, at, Vector2(big * 0.36, big * 0.4), SOCKET)
		p.eye(pen, head, at, Vector2(big * 0.28, big * 0.32))
	pen.on_surface(head, Vector3(0, -big * 0.36, big * 0.88), Vector2(big * 0.09, big * 0.12), SOCKET)
	var chin := head + Vector3(0, -big * open * 0.2, 0)
	if open > 0.1:
		pen.on_surface(chin, Vector3(0, -big * 0.74, big * 0.74), Vector2(big * 0.34, big * 0.24 * open), SOCKET)
		return
	line_on(pen, chin, Vector3(-big * 0.4, -big * 0.6, big * 0.7), Vector3(0, -big * 0.9, big * 0.86), Vector3(big * 0.4, -big * 0.6, big * 0.7), 0.7)
	for x: float in [-0.2, 0.0, 0.2]:
		line_on(pen, chin, Vector3(x * big, -big * 0.64, big * 0.8), Vector3(x * big, -big * 0.72, big * 0.8), Vector3(x * big, -big * 0.82, big * 0.8), 0.45)


## A tall hat in two leaves: a point from the front, a cleft from the side.
static func mitre(pen: PuppetPen, head: Vector3, big: float, tall: float, color: Color, trim: Color, lean := Vector3.ZERO) -> void:
	var base := head + Vector3(0, big * 0.72, 0)
	for way: float in [-1.0, 1.0]:
		var tip := base + Vector3(0, tall, way * big * 0.26) + lean
		pen.limb(base + Vector3(0, big * 0.5, 0), base + Vector3(0, tall * 0.62, way * big * 0.5) + lean * 0.3, tip, big * 0.76, big * 0.08, color)
	var front := base + Vector3(0, tall * 0.9, 0) + lean * 0.9
	pen.limb(base, base + Vector3(0, tall * 0.5, 0) + lean * 0.3, front, big * 0.17, big * 0.1, trim, false, false)
	pen.ball(base, Vector3(big * 0.9, big * 0.2, big * 0.86), trim, false)


## The two ribbons that hang behind a mitre.
static func ribbons(pen: PuppetPen, head: Vector3, big: float, long: float, color: Color, wave: float) -> void:
	pen.group(head + Vector3(0, 0, -big), -2.0)
	for side: float in [-1.0, 1.0]:
		var from := head + Vector3(side * big * 0.4, big * 0.6, -big * 0.7)
		pen.limb(from, from + Vector3(side * 2, -long * 0.4, -big * 0.5), from + Vector3(side * 3 + wave, -long, -big * 0.4), big * 0.18, big * 0.24, color)


## A staff that ends in a curl. [param way]: to which side it curls.
static func crook(pen: PuppetPen, foot: Vector3, top: Vector3, thick: float, color: Color, curl: float, way := 1.0) -> void:
	pen.limb(foot, (foot + top) / 2.0, top, thick, thick, color)
	var up := (top - foot).normalized()
	var out := Vector3(up.y * way, -up.x * way, 0)
	var over := top + up * curl * 1.5 + out * curl
	pen.limb(top, top + up * curl * 1.5, over, thick, thick, color)
	pen.limb(over, top + up * curl * 1.3 + out * curl * 2.0, top + up * curl * 0.4 + out * curl * 0.8, thick, thick * 0.8, color)


## A thin round plate that looks along [param normal] (one of the axes), painted
## on the side we see.
static func disc(pen: PuppetPen, at: Vector3, normal: Vector3, r: float, thick: float, edge: float, rim: Color, inside: Color) -> void:
	var flat := Vector3.ONE - normal.abs()
	pen.ball(at, flat * r + normal.abs() * thick, rim)
	var near := normal * signf(pen.depth_of(normal))
	pen.ball(at + near * thick * 0.8, flat * (r - edge) + normal.abs() * thick * 0.4, inside, false, false)


## A box with straight edges: only the faces we see.
static func box(pen: PuppetPen, at: Vector3, half: Vector3, front: Color, side: Color, top: Color, corner := 1.2) -> void:
	var x := Vector3(half.x, 0, 0)
	var y := Vector3(0, half.y, 0)
	var z := Vector3(0, 0, half.z)
	pen.slab(at - x + y - z, at + x + y - z, at + x + y + z, corner * 0.5, top)
	for way: float in [-1.0, 1.0]:
		if pen.depth_of(Vector3(0, 0, way)) > 0.12:
			pen.slab(at + z * way - x + y, at + z * way + x + y, at + z * way + x - y, corner, front)
		if pen.depth_of(Vector3(way, 0, 0)) > 0.12:
			pen.slab(at + x * way - z + y, at + x * way + z + y, at + x * way + z - y, corner, side)
