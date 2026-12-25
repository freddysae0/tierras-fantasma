extends "res://cartoon/bosses/robed.gd"
## The fairground Tarasca: painted cardboard on wheels, and under it the legs of
## those who carry it, who are too many. With "bare" the costume has come off:
## the hoops, the wheels and a head on a spring.

const HALF := Vector3(15, 11, 25)


func body(_card: Dictionary) -> Vector2:
	return Vector2(66, 66)


func face(_card: Dictionary) -> Vector3:
	return Vector3(0, 44, 46)


func draw(p: CreaturePuppet, pen: PuppetPen, card: Dictionary) -> void:
	var t := now(p)
	var push := p._lunge()
	var rocking := rock(p)
	var bare: bool = card.get("bare", false)
	var center := Vector3(rocking.x * 0.6, 25 + rocking.y, -6 + push * 8.0)
	pen.contact(Vector2(0, 0.5), pen.flat_radii(Vector3(20, 1, 34)) + Vector2(0, 3))
	_wheels(p, pen, center, card)
	if bare:
		_hoops(pen, center, card, t)
	else:
		_legs(p, pen, center, card, t)
		_costume(pen, center, card, t)
	var neck := center + Vector3(0, 8, 24)
	var head := neck + Vector3(sin(t * 1.9) * 2.5, 13 - push * 5.0, 11 + push * 13.0)
	pen.group((neck + head) / 2.0, 2.0)
	if bare:  # a spring
		for i in 5:
			var at := neck.lerp(head, i / 4.0)
			pen.limb(at + Vector3(-5, -1, 0), at + Vector3(0, -3, 2), at + Vector3(5, 1, 0), 1.3, 1.3, card["iron"], false)
	else:  # folded paper, like a concertina
		for i in 5:
			var at := neck.lerp(head, i / 4.0)
			pen.ball(at, Vector3(8.5 - (i % 2) * 1.6, 5.5, 8 - (i % 2) * 1.6), card["skin"] if i % 2 == 0 else card["paint"], false)
	_head(p, pen, head, card, t, bare)


func _wheels(p: CreaturePuppet, pen: PuppetPen, center: Vector3, card: Dictionary) -> void:
	var turn := p.walked / 11.0
	for end: float in [-1.0, 1.0]:
		for side: float in [-1.0, 1.0]:
			var at := Vector3(side * 19.0, 11, center.z + end * 17.0)
			pen.group(at, 1.0 if pen.depth_of(Vector3(side, 0, 0)) > -0.2 else -8.0)
			disc(pen, at, Vector3.RIGHT, 11.0, 2.6, 2.6, card["wood"], card["paint"])
			if pen.depth_of(Vector3(side, 0, 0)) < 0.2:
				continue
			var out := at + Vector3(side * 2.6, 0, 0)
			for i in 2:
				var a := turn + i * PI / 2.0
				var spoke := Vector3(0, sin(a), cos(a)) * 9.0
				pen.limb(out - spoke, out, out + spoke, 1.2, 1.2, card["wood"], false, false)
			pen.ball(out, Vector3(0.8, 2.8, 2.8), GOLD, false, false)


func _legs(p: CreaturePuppet, pen: PuppetPen, center: Vector3, card: Dictionary, t: float) -> void:
	for i in 4:
		for side: float in [-1.0, 1.0]:
			# Each one goes at its own pace: they cannot see each other.
			var turn := p._cycle() + i * 2.1 + (PI if side > 0.0 else 0.0)
			var raised := maxf(0.0, cos(turn)) * 4.5 if p.moving else maxf(0.0, sin(t * 2.0 + i * 1.9 + side)) * 1.6
			var foot := Vector3(side * 12.5, 2.6 + raised, center.z - 22.0 + i * 14.5 + (sin(turn) * 5.0 if p.moving else 0.0))
			var hip := Vector3(side * 10.0, 17, center.z - 22.0 + i * 14.5)
			pen.group(foot, -2.0)
			var stocking: Color = [card["paint"], Color("fff4dc"), card["wing"]][i % 3]
			pen.limb(hip, (hip + foot) / 2.0 + Vector3(side, 0, 2), foot + Vector3(0, 1.5, -1), 3.0, 2.6, stocking, false)
			pen.ball(foot + Vector3(0, 0, 1.5), Vector3(3.2, 2.6, 5.0), card["shoes"], false)


func _costume(pen: PuppetPen, center: Vector3, card: Dictionary, t: float) -> void:
	var skin: Color = card["skin"]
	var tail := center + Vector3(0, 4, -HALF.z)
	pen.group(tail, -3.0)
	var wag := sin(t * 2.6) * 7.0
	pen.limb(tail, tail + Vector3(-wag * 0.4, 2, -13), tail + Vector3(wag, 13, -19), 7.0, 2.4, skin)
	pen.limb(tail + Vector3(wag, 13, -19), tail + Vector3(wag, 17, -21), tail + Vector3(wag * 1.3, 24, -20), 5.0, 0.8, card["paint"])
	pen.group(center)
	for i in 4:  # paper spikes along the back
		var root := center + Vector3(0, HALF.y + 8.0, -19.0 + i * 12.0)
		pen.limb(root, root + Vector3(0, 5, -1), root + Vector3(sin(t * 3.0 + i) * 0.8, 13, -4), 5.4, 0.8, card["paint"] if i % 2 == 0 else GOLD)
	box(pen, center, HALF, skin, skin, skin.lightened(0.18), 3.0)
	box(pen, center + Vector3(0, HALF.y + 4.0, -1), Vector3(10, 5, 19), skin, skin, skin.lightened(0.18), 3.0)
	# Painted scales, a strip of parcel tape and the skirt that hides (badly) the legs.
	for side: float in [-1.0, 1.0]:
		if pen.depth_of(Vector3(side, 0, 0)) > 0.3:
			for i in 5:
				var at := center + Vector3(side * HALF.x, 5.0 if i < 3 else -2.0, -18.0 + (i % 3) * 13.0 + (6.5 if i > 2 else 0.0))
				pen.limb(at + Vector3(0, 1, -3), at + Vector3(0, -4.5, 0), at + Vector3(0, 1, 3), 0.8, 0.8, card["dark"], false, false)
			for i in 6:
				var at := center + Vector3(side * (HALF.x + 0.4), -HALF.y, -21.0 + i * 8.4)
				pen.limb(at, at + Vector3(0, -2, 0), at + Vector3(0, -5, 0), 4.2, 2.2, card["paint"] if i % 2 == 0 else GOLD, false, false)
			var tape := center + Vector3(side * (HALF.x + 0.2), 3, 12)
			pen.limb(tape + Vector3(0, 5, -4), tape, tape + Vector3(0, -5, 4), 1.9, 1.9, card["tape"], false, false)
	for way: float in [-1.0, 1.0]:
		if pen.depth_of(Vector3(0, 0, way)) > 0.3:
			for i in 4:
				var at := center + Vector3(-11.4 + i * 7.6, -HALF.y, way * (HALF.z + 0.4))
				pen.limb(at, at + Vector3(0, -2, 0), at + Vector3(0, -5, 0), 4.0, 2.2, card["paint"] if i % 2 == 0 else GOLD, false, false)


## What was under it: a cart, three hoops and what is left of the cardboard.
func _hoops(pen: PuppetPen, center: Vector3, card: Dictionary, t: float) -> void:
	var floor_at := center + Vector3(0, -8, 0)
	pen.group(floor_at, -3.0)
	box(pen, floor_at, Vector3(15, 2.4, 25), card["wood"], card["wood"], card["wood"].lightened(0.2), 1.5)
	for i in 4:
		var z := center.z - 22.0 + i * 14.5
		var left := Vector3(-14, floor_at.y, z)
		var right := Vector3(14, floor_at.y, z)
		var top := Vector3(center.x, center.y + 19, z)
		pen.group(Vector3(0, 0, z), 0.0)
		pen.limb(left, Vector3(-17, top.y, z), top, 2.0, 2.0, card["hoop"], false)
		pen.limb(right, Vector3(17, top.y, z), top, 2.0, 2.0, card["hoop"], false)
		if i in [0, 2]:  # rags of the costume, still hanging
			var from := top + Vector3(8 if i == 0 else -8, -4, 0)
			pen.limb(from, from + Vector3(0, -6, 3), from + Vector3(sin(t * 3.0 + i) * 3.0, -15, 2), 6.0, 1.0, card["skin"])
			pen.limb(top, top + Vector3(0, 5, 0), top + Vector3(-3, 11, -3), 4.4, 0.8, card["paint"], false)
	pen.group(center + Vector3(0, 0, 0), 3.0)
	var ridge := center + Vector3(0, 19, 0)
	pen.limb(ridge + Vector3(0, 0, -23), ridge + Vector3(0, 2, 0), ridge + Vector3(0, -2, 24), 1.9, 1.9, card["wood"], false)


func _head(p: CreaturePuppet, pen: PuppetPen, head: Vector3, card: Dictionary, t: float, bare: bool) -> void:
	var skin: Color = card["skin"]
	var bite := maxf(p._bite(), 0.22 + 0.08 * sin(t * 3.0))
	pen.group(head, 4.0)
	var jaw := head + Vector3(0, -7.0 - bite * 8.0, 9)
	box(pen, jaw, Vector3(9, 2.4, 11), card["belly"], card["belly"], Color("8c2438"), 1.6)
	pen.limb(jaw + Vector3(0, 3, 0), jaw + Vector3(0, 4, 10), jaw + Vector3(sin(t * 5.0) * 3.0, -5.0, 18), 3.2, 2.4, Color("ff6f7d"), false)
	pen.group(head, 8.0)
	for i in 5:  # a mane of paper flames
		var a := (i - 2) * 0.62
		var root := head + Vector3(sin(a) * 9.0, 3.0 + cos(a) * 5.0, -8)
		pen.limb(root, root + Vector3(sin(a) * 6, cos(a) * 6, -2), root + Vector3(sin(a) * 13 + sin(t * 3.0 + i), 3 + cos(a) * 11, -7), 5.0, 0.8, card["paint"] if i % 2 == 0 else GOLD)
	box(pen, head, Vector3(11.5, 6.5, 9), skin, skin, skin.lightened(0.18), 2.4)
	box(pen, head + Vector3(0, -1.5, 15), Vector3(9, 4.4, 8), skin, skin, skin.lightened(0.18), 2.4)
	for side: float in [-1.0, 1.0]:
		if pen.depth_of(Vector3(0, 0, 1)) > 0.2:
			pen.limb(head + Vector3(side * 4.4, 0.5, 23.2), head + Vector3(side * 4.4, 0.5, 23.2), head + Vector3(side * 4.2, 1.0, 23.2), 1.4, 1.4, PuppetPen.INK, false, false)
		if pen.depth_of(Vector3(side, 0, 0)) > 0.25 or pen.depth_of(Vector3(0, 0, 1)) > 0.2:
			for i in 4:  # teeth cut out with scissors
				var at := head + Vector3(side * 8.6, -5.6, 6.0 + i * 5.0)
				if i == 3:
					at = head + Vector3(side * 3.4, -5.6, 23)
				pen.limb(at, at, at + Vector3(0, -4.4, 0), 2.1, 0.4, Color.WHITE, false, false)
	for side: float in [-1.0, 1.0]:  # two balls for eyes, each one looking its own way
		var at := head + Vector3(side * 7.0, 9.5, 4)
		var fallen := bare and side > 0.0
		if fallen:
			var hang := at + Vector3(5, -9 + sin(t * 4.0), 6)
			pen.limb(at, at + Vector3(5, 3, 3), hang, 0.9, 0.9, card["iron"], false)
			at = hang
		pen.ball(at, Vector3.ONE * 6.0, Color("fffdf4"))
		p.eye(pen, at, Vector3(side * 0.9, 0.6, 5.6), Vector2(3.8, 4.2))
