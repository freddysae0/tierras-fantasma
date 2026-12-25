extends "res://cartoon/bosses/boss_parts.gd"
## A barnacle that has crowned itself: a cone of plates stuck to its rock, a face
## in the door and, out of the top, the feathers it fishes with. It never moves:
## it only opens and shuts.


func body(_card: Dictionary) -> Vector2:
	return Vector2(76, 86)


func face(_card: Dictionary) -> Vector3:
	return Vector3(0, 40, 56)


func fall_turn() -> float:
	return 0.0  # it is stuck: what falls is the crown


func draw(p: CreaturePuppet, pen: PuppetPen, card: Dictionary) -> void:
	var t := now(p)
	var push := p._lunge()
	var down := sunk(p)
	var shell: Color = card["color"]
	var rock: Color = card["rock"]
	pen.contact(Vector2(0, 2), Vector2(46, 21))
	pen.group(Vector3(0, 0, -4), -10.0)
	for i in 7:
		var a := TAU * i / 7.0 + 0.4
		pen.ball(Vector3(sin(a) * 33.0, 6.0 + (i % 3) * 1.5, cos(a) * 25.0), Vector3(12.0 + (i % 2) * 3.0, 8.0 + (i % 3) * 1.5, 11.0), rock)
	pen.ball(Vector3(0, 8, 0), Vector3(36, 12, 28), rock, false)
	for i in 3:  # weed on the rock
		var from := Vector3(-30.0 + i * 29.0, 9, 16)
		pen.group(from, 4.0)
		pen.limb(from, from + Vector3(sin(t * 1.5 + i) * 2.0, -5, 3), from + Vector3(sin(t * 1.5 + i) * 4.0, -8, 4), 3.0, 1.0, card["weed"])
	# Drawn in before the blow, wide open after it.
	var open := clampf(0.45 + p.breath() * 0.12 + push * 0.55, 0.0, 1.0) * (1.0 - down)
	var rim := 57.0 - minf(push, 0.0) * -4.0 + maxf(push, 0.0) * 4.0 + p.breath() * 0.5
	var mouth_wide := 11.0 + open * 5.0
	_feathers(p, pen, card, rim, open, push, down)
	for i in 8:  # the plates: thick at the foot, and each one of its own length
		var a := TAU * (i + 0.5) / 8.0
		var out := Vector3(sin(a), 0, cos(a) * 0.88)
		var tall := rim + (3.0 if i % 2 == 0 else -2.0)
		pen.group(out * 14.0, 0.0)
		pen.limb(out * 22.0 + Vector3(0, 19, 0), out * (20.0 + open * 2.0) + Vector3(0, 36, 0), out * mouth_wide + Vector3(0, tall, 0), 13.0, 6.2, shell if i % 2 == 0 else shell.lerp(card["belly"], 0.4))
		var low := out * 35.0 + Vector3(0, 22, 0)
		if pen.depth_of(out) > 0.25:  # their ridges
			pen.limb(low, out * 30.0 + Vector3(0, 32, 0), out * (mouth_wide + 5.0) + Vector3(0, tall - 5.0, 0), 1.0, 0.7, shell.darkened(0.2), false, false)
	var front := Vector3(0, 41.0, 8)
	pen.group(front + Vector3(0, 0, 14), 2.0)
	if cos(p._yaw) > 0.25:  # the door, and who lives there
		pen.on_surface(front, Vector3(0, 0, 15), Vector2(15.8, 14.6), card["belly"], 0.0, true)
		pen.on_surface(front, Vector3(0, -0.3, 15.6), Vector2(13.4, 12.2), card["dark"])
		for side: float in [-1.0, 1.0]:
			var at := Vector3(side * 5.8, 2.4, 15.8)
			p.eye(pen, front, at, Vector2(5.0, 5.8), card["eyes"])
			brow(pen, front, at + Vector3(0, 7.0, 0), side, 5.0, 1.6 + absf(push) * 1.4, 2.0, card["belly"])
		mouth(pen, front, Vector3(0, -7.6, 15.8), 5.0, -1.0, 0.25 + p._bite() * 0.55)
	if push > 0.1:  # the jet
		var from := front + Vector3(0, -7, 17)
		var far := from + Vector3(0, -16.0 * push, 34.0 * push)
		pen.group(far, 14.0)
		pen.limb(from, from + Vector3(0, 2, 16.0 * push), far, 3.2, 8.0 * push, WATER)
		for side: float in [-1.0, 1.0]:
			pen.ball(far + Vector3(side * 11.0, 4, -2), Vector3.ONE * 3.2 * push, WATER)
	for spot: Vector3 in [Vector3(-34, 12, 12), Vector3(35, 11, 10), Vector3(17, 9, 25), Vector3(-26, 11, -18), Vector3(24, 12, -19)]:
		pen.group(spot, 6.0)  # its court
		pen.limb(spot, spot + Vector3(0, 3, 0), spot + Vector3(0, 7, 0), 6.6, 3.4, shell.lerp(card["belly"], 0.55))
		pen.ball(spot + Vector3(0, 9.4, 0.4), Vector3(2.4, 1.3, 2.2), card["dark"], false, false)
	_crown(pen, card, rim + 3.0, mouth_wide, down)


## Curled combs that open like a hand.
func _feathers(p: CreaturePuppet, pen: PuppetPen, card: Dictionary, rim: float, open: float, push: float, down: float) -> void:
	var t := now(p)
	pen.group(Vector3.ZERO, 0.5)
	pen.ball(Vector3(0, rim - 3.0, 0), Vector3(13, 5, 12), card["dark"], false)
	for i in 6:
		var a := TAU * (i + 0.5) / 6.0
		var out := Vector3(sin(a), 0, cos(a))
		var wave := sin(t * 2.0 + i * 1.1) * 3.0
		var long := lerpf(9.0, 30.0, open)
		var root := out * 4.0 + Vector3(0, rim - 3.0, 0)
		var bend := root + out * 3.0 + Vector3(0, long * 1.15, 0)
		var tip := root + out * (8.0 + open * 15.0) + Vector3(wave, long * 0.78 - down * 16.0, maxf(push, 0.0) * 8.0)
		pen.group(out * 5.0, 1.0)
		pen.limb(root, bend, tip, 3.2, 1.4, card["plume"])
		var along := root.lerp(bend, 0.6).lerp(bend.lerp(tip, 0.6), 0.6)
		pen.limb(along, along + out * 3.0, along + out * 6.5 + Vector3(0, -4.5, 0), 1.7, 0.6, card["plume"])


func _crown(pen: PuppetPen, card: Dictionary, high: float, wide: float, down: float) -> void:
	# It goes round the rim; when he dies, it ends askew over the door.
	var tilt := down * 0.5
	var at := Vector3(0, high - down * 7.0, 0)
	var turned := func(v: Vector3) -> Vector3: return at + v.rotated(Vector3.BACK, tilt)
	for i in 8:
		var a := TAU * i / 8.0
		var out := Vector3(sin(a), 0, cos(a) * 0.9) * (wide + 6.0)
		var next := Vector3(sin(a + TAU / 8.0), 0, cos(a + TAU / 8.0) * 0.9) * (wide + 6.0)
		pen.group(out, 3.0)
		pen.limb(turned.call(out), turned.call((out + next) * 0.54), turned.call(next), 3.2, 3.2, card["gold"])
		pen.limb(turned.call(out), turned.call(out * 1.08 + Vector3(0, 6, 0)), turned.call(out * 1.2 + Vector3(0, 12, 0)), 3.4, 1.0, card["gold"])
		if i % 2 == 0:
			pen.ball(turned.call(out * 1.12 + Vector3(0, 0.6, 0)), Vector3(2.2, 2.4, 2.2), card["jewel"], false)
