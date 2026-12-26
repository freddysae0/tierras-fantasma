extends "res://cartoon/bosses/boss_parts.gd"
## A drowned boatswain full of water: a belly with somebody around it. "swell"
## says how full: 1 to begin with, more when he is about to burst, and 0 for what
## is left of him, all loose skin and legs.


func body(card: Dictionary) -> Vector2:
	var full: float = card["swell"]
	return Vector2(lerpf(30, 58, full), lerpf(76, 76, full))


func face(card: Dictionary) -> Vector3:
	return Vector3(0, body(card).y - 9.0, 34)


func draw(p: CreaturePuppet, pen: PuppetPen, card: Dictionary) -> void:
	var t := now(p)
	var full: float = card["swell"]
	var push := p._lunge()
	var skin: Color = card["color"]
	var shirt: Color = card["shirt"]
	# About to burst, he shakes.
	var shake := sin(t * 31.0) * maxf(0.0, full - 1.0) * 5.0
	var slosh := (sin(p._cycle()) * 3.0 if p.moving else sin(t * 1.7) * 0.9) * full + shake
	var fat := lerpf(8.5, 27.0, full) * (1.0 + p.breath() * 0.012)
	var high := lerpf(16.0, 24.0, full) * (1.0 - p.breath() * 0.012)
	var leg := lerpf(22.0, 6.0, full)
	var bob := absf(cos(p._cycle())) * 2.0 if p.moving else p.breath() * 0.5
	var center := Vector3(slosh, leg + high * 0.92 + bob, push * 6.0)
	pen.contact(Vector2(0, 0.5), Vector2(fat + 7.0, fat * 0.45 + 4.0))
	if not is_dead(p):  # the puddle he leaves
		pen.group(Vector3.ZERO, -60.0)
		pen.ellipse(Vector2(0, 2), Vector2(fat * 1.25 + 6.0, fat * 0.45 + 5.0), Color(WATER, 0.45))
	for side: float in [-1.0, 1.0]:
		var at := foot(p, side, lerpf(6.0, 12.0, full), 7.0, 4.0) + Vector3(0, 3, 2)
		var hip := Vector3(side * lerpf(5.0, 11.0, full), leg + 5.0 + bob, 0)
		pen.group(at, -6.0)
		pen.limb(hip, (hip + at) / 2 + Vector3(side * 1.5, 0, 2), at + Vector3(0, 2, -1), 5.0, 4.2, card["legs"])
		pen.ball(at + Vector3(0, -0.4, 1.5), Vector3(5.2, 3.2, 6.6), card["boots"])
	pen.group(Vector3.ZERO)
	pen.ball(center, Vector3(fat, high, fat * 0.96), skin)
	if full > 0.5:
		pen.on_surface(center, Vector3(0, high * 0.02, fat * 0.72), Vector2(fat * 0.52, high * 0.5), card["belly"])
		pen.on_surface(center, Vector3(0, -high * 0.02, fat * 0.8), Vector2(1.7, 2.2), skin.darkened(0.45))
		# Water in the light: what is inside is not him.
		pen.on_surface(center, Vector3(-fat * 0.27, high * 0.12, fat * 0.74), Vector2(2.4, 4.6), Color(1, 1, 1, 0.75), 0.5)
	else:
		for i in 3:  # what the belly has left: skin that hangs in folds
			var low := center + Vector3(sin(t * 2.2 + i) * 0.8, -high * 0.5 - i * 3.6, 1.5)
			pen.ball(low, Vector3(fat * (1.18 - i * 0.12), 4.8, fat * 0.95), skin.lerp(card["belly"], i * 0.4))
	# The shirt was his size once.
	var chest := center + Vector3(0, high * lerpf(0.42, 0.48, full), -1.0)
	var wide := lerpf(13.0, fat * 0.94, clampf(full, 0.0, 1.0))
	pen.group(Vector3.ZERO, 1.0)
	pen.ball(chest, Vector3(wide, high * lerpf(0.72, 0.62, full), wide * 0.92), shirt)
	for i in 2:
		var high_up := -high * (0.02 + 0.2 * i)
		if i == 0 or full < 0.5:
			pen.on_surface(chest, Vector3(0, high_up, wide * 0.9), Vector2(1.6, 1.6), card["gold"], 0.0, true)
	for side: float in [-1.0, 1.0]:
		var from := chest + Vector3(side * wide * 0.82, high * 0.2, 0)
		var swing := sin(p._cycle() + (PI if side > 0.0 else 0.0)) * 5.0 if p.moving else 0.0
		var hand := from + Vector3(side * (6.0 + full * 3.0), -15.0 - (1.0 - full) * 6.0 + p.breath(), 5.0 + swing)
		hand += Vector3(-side * maxf(push, 0.0) * 6.0, absf(push) * 13.0, push * 13.0)
		arm_group(pen, from, 8.0 + fat * 0.5)
		pen.limb(from, from + Vector3(side * 10, -4, 2), hand, lerpf(3.6, 6.0, full), 3.6, skin)
		pen.limb(from, from + Vector3(side * 5, -1, 1), from.lerp(hand, 0.3) + Vector3(side * 3.5, 0, 0), lerpf(5.4, 7.6, full), lerpf(5.2, 6.4, full), shirt)
		pen.ball(hand, Vector3.ONE * lerpf(4.6, 5.6, full), skin)
		if not is_dead(p):
			drops(pen, t * 0.7 + side * 0.23 + 1.0, hand + Vector3(0, -5, 0), maxf(hand.y - 6.0, 3.0), 1.5, WATER)
	_head(p, pen, card, center + Vector3(slosh * 0.4, high + lerpf(8.5, 5.0, full), 2.0 + push * 3.0), push)


func _head(p: CreaturePuppet, pen: PuppetPen, card: Dictionary, head: Vector3, push: float) -> void:
	var skin: Color = card["color"]
	var puffed := maxf(0.0, -push) * 2.6
	var big := Vector3(11.0 + puffed, 9.8, 10.2)
	var weed: Color = card["weed"]
	pen.group(head, 6.0)
	pen.limb(head + Vector3(-9, -8.5, 0), head + Vector3(0, -11.5, 8), head + Vector3(9, -8.5, 0), 3.0, 3.0, card["cloth"])
	pen.ball(head, big, skin)
	# The kerchief on his head, with its knot behind.
	var top := head + Vector3(0, 4.6, -1.4)
	pen.ball(top, Vector3(11.0, 7.0, 10.2), card["cloth"])
	for side: float in [-1.0, 1.0]:
		var knot := head + Vector3(side * 0.6, 3.0, -10.5)
		pen.group(knot, 5.0)
		pen.limb(knot, knot + Vector3(side * 3, 0, -3), knot + Vector3(side * 4.5, -6.0 + p.breath(), -4), 2.0, 2.8, card["cloth"])
	pen.group(head + Vector3(0, 0, 4), 7.0)
	if seen(pen, Vector3(0, -1, 9)) > 0.0:
		mouth(pen, head, Vector3(0, -6.4, 8.0), 3.6, -1.4, maxf(p._bite() * 0.9, 0.0))
		for side: float in [-1.0, 1.0]:  # a moustache of seaweed that drips
			var at := head + Vector3(side * 0.8, -3.2, 10.2)
			pen.limb(at, at + Vector3(side * 5.5, 1.5, -0.5), at + Vector3(side * 8.0, -7.5 + p.breath() * 0.6, -3.0), 2.7, 1.3, weed)
		pen.on_surface(head, Vector3(0, -1.4, 10.6), Vector2(2.7, 2.3), skin.lerp(Color("d0605a"), 0.45), 0.0, true)
	for side: float in [-1.0, 1.0]:
		p.eye(pen, head, Vector3(side * 4.6, 2.2, 9.0), Vector2(3.5, 3.9), card["eyes"])
	for side: float in [-1.0, 1.0]:
		brow(pen, head, Vector3(side * 4.6, 6.4, 8.8), side, 3.4, 1.0 + absf(push) * 1.4, 1.5, weed.darkened(0.25))
	if push > 0.1:  # all that water has to come out somewhere
		var from := head + Vector3(0, -6, 10)
		var far := from + Vector3(0, -10.0 * push, 30.0 * push)
		pen.group(far, 12.0)
		pen.limb(from, from + Vector3(0, 4, 14.0 * push), far, 2.4, 5.4 * push, WATER)
		for side: float in [-1.0, 1.0]:
			pen.ball(far + Vector3(side * 7, 4 + side * 2, 3) * push, Vector3.ONE * 2.2, WATER)
