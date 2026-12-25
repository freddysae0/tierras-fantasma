extends BossShape
## Parts that several bosses share: a mouth, a brow, an arm that knows whether
## it is in front of the body, a robe... Nothing here is kept between two poses.

const MOUTH := Color("5a1a2e")
const WATER := Color("7fd0e6")


## The time of its own: no two of them move at once.
static func now(p: CreaturePuppet) -> float:
	return p._time + p._seed


static func is_dead(p: CreaturePuppet) -> bool:
	return p.action.kind == UnitAction.Kind.DEATH


## 0 alive, 1 on the ground: for those that sink instead of falling.
static func sunk(p: CreaturePuppet) -> float:
	return smoothstep(0.0, 0.8, maxf(0.0, p.action.progress(UnitAction.Kind.DEATH)))


## How much something at [param from] looks at us, from 0 to 1.
static func seen(pen: PuppetPen, from: Vector3) -> float:
	return clampf(pen.depth_of(from) / maxf(from.length(), 0.01), 0.0, 1.0)


## A mouth on a ball. [param smile]: how far its corners are over the middle.
static func mouth(pen: PuppetPen, center: Vector3, from: Vector3, wide: float, smile: float, open := 0.0) -> void:
	var front := seen(pen, from)
	if front < 0.25:
		return
	if open > 0.08:
		pen.on_surface(center, from, Vector2(wide * 0.85, wide * open), MOUTH, 0.0, true)
		return
	var at := pen.project(center + from)
	var half := wide * (front * 0.5 + 0.5)
	pen.flat_limb(at + Vector2(-half, -smile * 0.5), at + Vector2(0, smile), at + Vector2(half, -smile * 0.5), 0.75, 0.75, PuppetPen.INK, false, false)


## The brow of one eye. [param tilt]: angry if positive, sad if negative.
static func brow(pen: PuppetPen, center: Vector3, from: Vector3, side: float, wide: float, tilt: float, thick := 1.1, color := PuppetPen.INK) -> void:
	var front := seen(pen, from)
	if front < 0.3:
		return
	var at := pen.project(center + from)
	var half := wide * (front * 0.5 + 0.5)
	pen.flat_limb(at + Vector2(-side * half, tilt), at, at + Vector2(side * half, -tilt), thick, thick * 0.8, color, false, false)


## Starts the group of an arm: over the body, unless it is the far one.
static func arm_group(pen: PuppetPen, from: Vector3, near := 7.0, far := -12.0) -> void:
	pen.group(from, near if pen.depth_of(from) > -4.0 else far)


## Where a foot is when it walks.
static func foot(p: CreaturePuppet, side: float, apart: float, long: float, lift: float) -> Vector3:
	if not p.moving:
		return Vector3(side * apart, 0, 0)
	var phase := p._cycle() + (0.0 if side > 0.0 else PI)
	return Vector3(side * apart, maxf(0.0, cos(phase)) * lift, sin(phase) * long)


## A habit down to the floor, in the group that is open: wide below, narrow above.
static func robe(pen: PuppetPen, top: Vector3, hem: Vector3, narrow: float, wide: Vector3, color: Color) -> void:
	pen.ball(hem, wide, color)
	pen.limb(top, (top + hem) / 2.0 + Vector3(0, 0, 1), hem + Vector3(0, wide.y * 0.45, 0), narrow, wide.x * 0.86, color)


## Drops that fall one after another from [param from], [param high] over the ground.
static func drops(pen: PuppetPen, t: float, from: Vector3, high: float, big: float, color: Color) -> void:
	var fall := fmod(t, 1.0)
	var at := from + Vector3(0, -high * fall * fall, 0)
	pen.ball(at, Vector3(big * 0.75, big * (1.0 + fall * 0.6), big * 0.75) * minf(1.0, fall * 4.0 + 0.2), color, false)
