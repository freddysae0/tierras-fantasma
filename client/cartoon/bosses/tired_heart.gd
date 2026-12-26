extends "res://cartoon/bosses/boss_parts.gd"
## The heart of an old whale. It is not the enemy: it is what the enemy grows on.
## "rest" is the seconds between two beats and "crust" how much of it the White
## has covered, from 0 to 1.


func body(_card: Dictionary) -> Vector2:
	return Vector2(72, 90)


func face(_card: Dictionary) -> Vector3:
	return Vector3(0, 38, 66)


func fall_turn() -> float:
	return 0.0


## Two thumps and a silence.
static func beat(t: float, rest: float) -> float:
	var at := fmod(t, rest)
	return exp(-pow((at - 0.16) / 0.09, 2.0)) + 0.6 * exp(-pow((at - 0.44) / 0.1, 2.0))


func draw(p: CreaturePuppet, pen: PuppetPen, card: Dictionary) -> void:
	var t := now(p)
	var push := p._lunge()
	var down := sunk(p)
	var thump := beat(t, float(card["rest"])) if not is_dead(p) else 0.0
	thump += push * 1.3
	var flesh: Color = card["color"]
	var full := 1.0 + thump * 0.075 - down * 0.1
	var low := 1.0 - down * 0.25
	pen.contact(Vector2(0, 1), Vector2(38, 16))
	for i in 5:  # it hangs in the middle of its own roots
		var a := TAU * (i + 0.5) / 5.0 + 0.3
		var out := Vector3(sin(a), 0, cos(a))
		pen.group(out * 20.0, -8.0)
		pen.limb(out * 12.0 + Vector3(0, 12, 0), out * 28.0 + Vector3(0, 11, 0), out * (37.0 + (i % 2) * 5.0) + Vector3(0, 1.8, 0), 5.6, 1.6, card["vein"] if i % 2 == 0 else card["blue"])
	_vessels(p, pen, card, thump, low)
	var center := Vector3(0, 34.0 * low, 0)
	pen.group(Vector3.ZERO)
	# A heart of cards that has lived: one lobe hangs more than the other.
	for side: float in [-1.0, 1.0]:
		var lobe := center + Vector3(side * 14.5 * full, (11.0 - side * 1.5) * low, 0)
		pen.ball(lobe, Vector3(18.5, 17.0 * low, 17.0) * full, flesh, false)
		pen.limb(lobe, center + Vector3(side * 15.0 * full, -10, 0), center + Vector3(side * 1.5, -22.0 * low, 1), 17.5 * full, 8.5, flesh, side > 0.0)
	pen.ball(center + Vector3(0, 0, 0), Vector3(23, 21 * low, 18) * full, flesh, false, false)
	pen.on_surface(center, Vector3(-18, 17, 10) * full, Vector2(6.5, 4.0), card["belly"], -0.6)
	for side: float in [-1.0, 1.0]:  # veins on its back
		if cos(p._yaw) < -0.2:
			var from := center + Vector3(0, 14, -17)
			pen.limb(from, from + Vector3(side * 8, -8, 0), from + Vector3(side * 12.0, -20, 1), 1.8, 0.8, card["vein"], false, false)
	_crust(pen, card, center, full)
	_sad_face(p, pen, card, center, full, push)


## The pipes on its top, that jump with each beat.
func _vessels(p: CreaturePuppet, pen: PuppetPen, card: Dictionary, thump: float, low: float) -> void:
	var top := Vector3(0, 52.0 * low, 0)
	var jump := thump * 2.0
	pen.group(Vector3(0, 0, -5), -4.0)
	pen.limb(top + Vector3(-7, -6, -2), top + Vector3(-9, 30.0 + jump, -2), top + Vector3(15, 25.0 + jump, -3), 8.2, 6.8, card["vein"])
	pen.limb(top + Vector3(15, 25.0 + jump, -3), top + Vector3(23, 23.0 + jump, -3), top + Vector3(25, 13.0 + jump, -3), 6.8, 6.0, card["vein"])
	pen.group(Vector3(0, 0, -2), -2.0)
	pen.limb(top + Vector3(9, -6, 1), top + Vector3(10, 9, 1), top + Vector3(4, 17.0 + jump, 2), 7.0, 5.6, card["blue"])
	pen.ball(top + Vector3(3.4, 18.6 + jump, 2), Vector3(6.6, 3.0, 6.4), card["blue"])
	pen.ball(top + Vector3(3.4, 19.8 + jump, 2), Vector3(3.8, 1.3, 3.6), MOUTH, false, false)
	for i in 2:
		var stub := top + Vector3(-9.0 + i * 8.0, 20.0 + jump - i * 0.5, -2)
		pen.group(stub, -6.0)
		pen.limb(stub, stub + Vector3(-1 + i, 7, 0), stub + Vector3(-3.0 + i * 3.0, 14.0 + p.breath(), 0), 4.2, 3.6, card["vein"])


## Pale plates, like salt or old plaster, that have grown from its left side.
func _crust(pen: PuppetPen, card: Dictionary, center: Vector3, full: float) -> void:
	var much: float = card["crust"]
	var white: Color = card["white"]
	var plates := [Vector4(27, 9, 5, 9.5), Vector4(22, 22, 3, 8.5), Vector4(23, -5, 4, 9.0), Vector4(20, 12, 11, 7.4),
			Vector4(14, 24, 9, 7.0), Vector4(20, 5, -12, 9.0), Vector4(17, -16, 5, 7.0), Vector4(12, 20, -12, 8.0),
			Vector4(4, 27, 2, 6.4), Vector4(10, -8, -14, 7.4), Vector4(-6, 24, -9, 7.0), Vector4(-14, 26, 4, 6.6),
			Vector4(-24, 18, -6, 7.6), Vector4(-26, 4, -5, 7.4)]
	for i in roundi(plates.size() * much):
		var plate: Vector4 = plates[i]
		var out := Vector3(plate.x, plate.y, plate.z) * full
		var at := center + out
		pen.group(Vector3(out.x, 0, out.z), 3.0 if pen.depth_of(out) > -6.0 else -12.0)
		pen.ball(at, Vector3(plate.w, plate.w * 0.9, plate.w * 0.8), white if i % 2 == 0 else white.darkened(0.08))
		if i % 3 == 0 and plate.z < 10.0:  # spikes, where it is alive
			pen.limb(at + Vector3(0, 2, 0), at + out.normalized() * 8.0 + Vector3(0, 3, 0), at + out.normalized() * 17.0 + Vector3(0, 5, 0), 3.6, 0.6, white)


func _sad_face(p: CreaturePuppet, pen: PuppetPen, card: Dictionary, center: Vector3, full: float, push: float) -> void:
	pen.group(center + Vector3(0, 0, 14), 6.0)
	var deep := 18.6 * full
	for side: float in [-1.0, 1.0]:
		var at := Vector3(side * 8.0 - 3.0, 4.0, deep)
		p.eye(pen, center, at, Vector2(6.0, 7.0), card["eyes"])
		if p.action.kind == UnitAction.Kind.NONE and not p.blinking() and seen(pen, at) > 0.12:
			pen.on_surface(center, at + Vector3(0, 4.6, 0.6), Vector2(6.6, 3.8), card["color"], -side * 0.28)
		brow(pen, center, at + Vector3(0, 10.0, -1.0), side, 5.0, -2.6 - absf(push), 1.7)
	mouth(pen, center, Vector3(-3, -8.5, deep - 1.0), 4.6, -2.2, p._bite() * 0.9)
	if not is_dead(p) and seen(pen, Vector3.BACK) > 0.4:  # one tear at a time
		var fall := fmod(now(p) * 0.35, 1.0)
		var tear := center + Vector3(-13.5, -1.0 - fall * 17.0, deep - fall * 5.0)
		pen.ball(tear, Vector3(2.0, 2.8, 1.6) * minf(1.0, fall * 5.0 + 0.1), WATER)
