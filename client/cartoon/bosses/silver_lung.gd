extends "res://cartoon/bosses/boss_parts.gd"
## The lung of the mine: two lobes of silver that hang from a windpipe and are
## part of the room. It only breathes, and has a seal nailed in it. "pace" is how
## fast; when it coughs, it is all short jerks.


func body(_card: Dictionary) -> Vector2:
	return Vector2(80, 84)


func face(_card: Dictionary) -> Vector3:
	return Vector3(0, 32, 74)


func fall_turn() -> float:
	return 0.0  # it stays where it always was, empty


func draw(p: CreaturePuppet, pen: PuppetPen, card: Dictionary) -> void:
	var t := now(p) * float(card["pace"])
	var air := sin(t)
	air = signf(air) * pow(absf(air), 0.7)  # it holds it at both ends
	if card.get("cough", false):
		air += sin(now(p) * 17.0) * 0.35
	var push := p._lunge()
	air = air - push * 1.3 if p.action.kind == UnitAction.Kind.ATTACK else air
	air = lerpf(air, -2.4, sunk(p))
	var silver: Color = card["color"]
	var pale: Color = card["belly"]
	var full := 1.0 + air * 0.075
	pen.contact(Vector2(0, 1), Vector2(44, 17) * full)
	for i in 6:  # the veins it holds on to the rock with
		var a := TAU * (i + 0.5) / 6.0
		var out := Vector3(sin(a), 0, cos(a))
		var from := out * 20.0 + Vector3(0, 9, 0)
		var side := Vector3(out.z, 0, -out.x) * (6.0 if i % 2 == 0 else -6.0)
		pen.group(out * 26.0, -20.0)
		pen.limb(from, out * 34.0 + Vector3(0, 2, 0), out * (46.0 + 5.0 * (i % 2)) + side + Vector3(0, 1.0, 0), 5.0, 1.0, card["vein"])
		pen.limb(out * 36.0 + Vector3(0, 1.6, 0), out * 40.0 - side * 0.6, out * 43.0 - side * 1.7, 2.2, 0.8, card["vein"])
	_windpipe(pen, card, air)
	for side: float in [-1.0, 1.0]:
		var middle := Vector3(side * 19.5 * full, 29.0 + air * 1.6, 0)
		pen.group(middle, 0.0)
		# Wide below and narrow above, with the notch where the heart would be.
		pen.ball(middle + Vector3(side * 1.5, -9, 0), Vector3(19.0 * full, 17.5 * full, 17.0 * full), silver)
		pen.limb(middle + Vector3(side * 1.5, -6, 0), middle + Vector3(side * 3.0, 10, 0), middle + Vector3(-side * 5.0, 25.0 + air, -1), 18.0 * full, 9.5 * full, silver)
		pen.ball(middle + Vector3(-side * 6.0, -17, 6), Vector3(9.5, 8.0, 9.0) * full, silver)
		for spot: Vector3 in [Vector3(9, -14, 13), Vector3(12, 10, 10), Vector3(-9, -13, -14), Vector3(2, 9, -14), Vector3(13, -4, -11)]:
			pen.on_surface(middle, spot * Vector3(side, 1, 1) * full, Vector2(4.4, 3.8) * full, card["cell"], side * 0.3)
		pen.on_surface(middle, Vector3(-9, 14, 11) * full, Vector2(2.6, 6.4), pale, 0.5)
		# A face that would rather be asleep.
		var at := Vector3(-side * 4.0, 5.0, 15.5 * full)
		if cos(p._yaw) < 0.3:
			continue
		if p.action.kind == UnitAction.Kind.NONE and not card.get("cough", false):
			_drowsy(p, pen, middle, at, card)
		else:
			p.eye(pen, middle, at, Vector2(5.2, 5.8), card["eyes"])
		brow(pen, middle, at + Vector3(0, 9.0, 0), side, 4.8, -2.0 + maxf(push, 0.0) * 4.0, 1.5)
	var chin := Vector3(0, 22.0 + air, 17.0 * full)
	pen.group(chin, 6.0)
	if seen(pen, Vector3.BACK) > 0.3:
		mouth(pen, Vector3(0, 22.0 + air, 0), Vector3(0, 0, chin.z), 7.0, -1.8, maxf(p._bite(), 0.75 if card.get("cough", false) else 0.3 + air * 0.25))
	_seal(pen, card, Vector3(26.0 * full, 41.0 + air * 2.0, 12.0))
	if push > 0.05:
		for i in 6:  # the air goes out along the floor
			var a := TAU * i / 6.0 + 0.5
			var far := Vector3(sin(a), 0, cos(a)) * (34.0 + 22.0 * push) + Vector3(0, 7, 0)
			pen.group(far, 4.0)
			pen.ball(far, Vector3(6.5, 5.0, 6.5) * push, card["gas"])


## Half-shut: the white is seen only under the lid.
func _drowsy(p: CreaturePuppet, pen: PuppetPen, center: Vector3, at: Vector3, card: Dictionary) -> void:
	p.eye(pen, center, at, Vector2(5.2, 5.8), card["eyes"])
	if not p.blinking() and seen(pen, at) > 0.12:
		pen.on_surface(center, at + Vector3(0, 3.0, 0.8), Vector2(5.7, 3.6), card["belly"], 0.0, true)


func _windpipe(pen: PuppetPen, card: Dictionary, air: float) -> void:
	var pipe: Color = card["pipe"]
	var fork := Vector3(0, 58.0 + air, -2)
	pen.group(fork, -3.0)
	for side: float in [-1.0, 1.0]:
		pen.limb(fork, fork + Vector3(side * 6, -4, 0), Vector3(side * 15.0, 46.0 + air, -1), 5.0, 5.0, pipe)
	pen.limb(fork + Vector3(0, -2, 0), fork + Vector3(0, 10, 0), fork + Vector3(0, 21, -1), 6.0, 7.0, pipe)
	for i in 4:  # its rings
		var at := pen.project(fork + Vector3(0, 1.0 + i * 5.6, 5))
		pen.flat_limb(at + Vector2(-5.6, -1.4), at + Vector2(0, 1.8), at + Vector2(5.6, -1.4), 0.8, 0.8, pipe.darkened(0.3), false, false)
	var top := fork + Vector3(0, 23.0, -1)
	pen.group(top, 2.0)
	pen.ball(top, Vector3(8.8, 3.4, 8.8), pipe)
	pen.ball(top + Vector3(0, 1.4, 0), Vector3(5.4, 1.4, 5.4) * (1.0 + air * 0.12), MOUTH, false, false)


## The seal that somebody nailed in it, and what hurts around it.
static func _seal(pen: PuppetPen, card: Dictionary, at: Vector3) -> void:
	pen.group(at, 6.0 if pen.depth_of(at) > -8.0 else -14.0)
	pen.ball(at + Vector3(0, 0, -1.5), Vector3(7.6, 6.8, 4.5), card["sore"])
	pen.limb(at, at + Vector3(3, 5, 5), at + Vector3(6, 10, 10), 2.2, 3.0, card["iron"])
	var head := at + Vector3(6.5, 11, 11)
	pen.ball(head, Vector3(6.4, 6.4, 4.0), card["iron"])
	pen.on_surface(head, Vector3(0, 0, 4.2), Vector2(3.7, 3.7), card["wax"], 0.0, true)
