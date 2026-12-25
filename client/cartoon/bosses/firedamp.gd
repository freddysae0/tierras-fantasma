extends "res://cartoon/bosses/boss_parts.gd"
## A foreman made of gas: a cloud with fists, a helmet that nobody is wearing and
## a candle over it, which is the worst place for a candle.


func body(_card: Dictionary) -> Vector2:
	return Vector2(54, 80)


func face(_card: Dictionary) -> Vector3:
	return Vector3(0, 55, 46)


func draw(p: CreaturePuppet, pen: PuppetPen, card: Dictionary) -> void:
	var t := now(p)
	var push := p._lunge()
	var gas: Color = card["color"]
	var pale: Color = card["belly"]
	var full := 1.0 + p.breath() * 0.03 - minf(push, 0.0) * 0.16 - maxf(push, 0.0) * 0.08
	var chest := Vector3(sin(t * 1.4) * 1.5, 39.0 + sin(t * 2.0) * 1.6, push * 9.0)
	pen.contact(Vector2(0, 1), Vector2(22, 9), 0.26)
	if not is_dead(p):
		pen.glow(pen.project(chest), Vector2(48, 50) * full, Color(gas, 0.22))
	for i in 4:  # bits of him that get away
		var rise := fmod(t * 0.3 + i * 0.25, 1.0)
		var at := Vector3(sin(i * 2.4 + t * 0.7) * 27.0, 12.0 + rise * 52.0, cos(i * 2.4) * 14.0)
		if not is_dead(p):
			pen.group(at, -14.0 if at.z < 0.0 else 2.0)
			pen.ball(at, Vector3.ONE * (4.6 * sin(PI * rise) + 0.2), pale)
	pen.group(Vector3.ZERO)
	# From the ground up, like smoke from a crack.
	var lag := -p.effort() * 10.0
	for i in 6:
		var up := i / 5.0
		var curl := Vector3(sin(t * 2.2 + i * 0.9) * lerpf(6.5, 1.0, up), lerpf(4.0, 31.0, up), lag * (1.0 - up))
		pen.ball(curl, Vector3.ONE * lerpf(2.2, 13.5, pow(up, 0.8)), gas, false)
	for i in 7:  # one cloud, one outline
		var a := TAU * i / 7.0 + 0.3
		var puff := chest + Vector3(cos(a) * 14.0, sin(a) * 9.0 + 1.0, sin(a * 2.0) * 5.0) * full
		pen.ball(puff, Vector3.ONE * (8.6 + sin(t * 2.3 + i * 1.9) * 1.1) * full, gas)
	pen.ball(chest, Vector3(17, 15, 14) * full, gas, false)
	pen.on_surface(chest, Vector3(0, 1, 12) * full, Vector2(10.5, 7.5) * full, pale)
	for i in 2:  # it curls inside
		var curl := pen.project(chest + Vector3(-3.0 + i * 7.0, 3.0 - i * 3.5, 14))
		if cos(p._yaw) > 0.2:
			pen.flat_limb(curl + Vector2(-3.4, 0), curl + Vector2(0, -5.0), curl + Vector2(3.0, 0.6), 0.8, 0.8, gas.darkened(0.28), false, false)
	for side: float in [-1.0, 1.0]:
		var from := chest + Vector3(side * 17, 5, 0)
		var swing := sin(p._cycle() + side) * 5.0 if p.moving else sin(t * 1.9 + side) * 1.5
		var fist := from + Vector3(side * 14, -11.0 + swing, 8) + Vector3(-side * 9.0 * maxf(push, 0.0), absf(push) * 13.0, push * 17.0)
		arm_group(pen, from, 10.0)
		for i in 2:  # no arm: only what drifts between the shoulder and the fist
			var gap := (i + 1) / 3.0
			pen.ball(from.lerp(fist, gap) + Vector3(side * 4.0, 2.0 + sin(t * 3.0 + i * 2.0 + side), 0), Vector3.ONE * (4.6 - i * 1.3), gas)
		pen.ball(fist, Vector3(9.0, 8.2, 9.0), gas)
		pen.ball(fist + Vector3(-side * 3.5, 3.6, 5.0), Vector3.ONE * 3.7, gas)
		for i in 2:
			pen.on_surface(fist, Vector3(i * 4.0 - 2.0, -1.5, 7.4), Vector2(0.7, 2.4), gas.darkened(0.3))
	_head(p, pen, card, chest + Vector3(0, 22.0 * full, 3.0 + push * 3.0), push, full)


func _head(p: CreaturePuppet, pen: PuppetPen, card: Dictionary, head: Vector3, push: float, full: float) -> void:
	var t := now(p)
	var gas: Color = card["color"]
	pen.group(head, 9.0)
	pen.ball(head + Vector3(-8, -5, 0), Vector3.ONE * 7.2 * full, gas)
	pen.ball(head + Vector3(8, -5, 0), Vector3.ONE * 7.2 * full, gas)
	pen.ball(head, Vector3(13.0, 11.6, 11.5), gas, false)
	for side: float in [-1.0, 1.0]:
		p.eye(pen, head, Vector3(side * 5.2, 0.6, 10.4), Vector2(4.0, 4.5), card["eyes"])
		brow(pen, head, Vector3(side * 5.2, 5.2, 10.6), side, 4.6, 1.8 + absf(push), 1.7)
	mouth(pen, head, Vector3(0, -6.8, 9.6), 6.0, -1.6, 0.22 + p._bite() * 0.6)
	if p._bite() < 0.3 and seen(pen, Vector3(0, -6.8, 9.6)) > 0.5:
		for i in 3:
			pen.on_surface(head, Vector3(-3.0 + i * 3.0, -6.2, 10.2), Vector2(1.1, 0.9), Color("fffbe0"))
	# The helmet jumps with every blow: it is only lent.
	var hat := head + Vector3(0, 9.0 + absf(push) * 3.0, -0.8)
	pen.group(hat, 12.0)
	pen.ball(hat, Vector3(16.0, 3.2, 15.0), card["helmet"])
	pen.ball(hat + Vector3(0, 3.6, -0.4), Vector3(12.4, 9.0, 11.8), card["helmet"])
	pen.on_surface(hat + Vector3(0, 3.6, -0.4), Vector3(-5, 5, 9), Vector2(2.6, 1.7), card["helmet"].lightened(0.5), -0.5)
	var candle := hat + Vector3(0, 8.0, 9.4)
	pen.group(candle, 14.0 if cos(p._yaw) > -0.2 else -8.0)
	pen.ball(candle + Vector3(0, -1, -1.0), Vector3(4.6, 2.6, 3.0), card["iron"])
	pen.limb(candle, candle + Vector3(0, 3, 0), candle + Vector3(0, 6.5, 0), 2.4, 2.2, Color("fff3d6"))
	if not is_dead(p):
		var flame := candle + Vector3(0, 10.5, 0)
		var flick := sin(t * 13.0) * 1.2
		pen.limb(flame, flame + Vector3(flick * 0.4, 4, 0), flame + Vector3(flick, 9.0 + absf(push) * 6.0, -p.effort() * 5.0), 3.2 + absf(push), 0.6, Color("ff9a2e"))
		pen.ball(flame + Vector3(0, 0.2, 0.6), Vector3(1.7, 2.4, 1.6), Color("fff0a0"), false, false)
		pen.glow(pen.project(flame), Vector2.ONE * (17.0 + flick * 2.0), Color("ffb04a", 0.4))
	if push > 0.1:  # he breathes out
		for i in 4:
			var far := head + Vector3((i % 2 * 2 - 1) * 5.0 * i * 0.6, -8.0 - i * 1.5, 12.0 + i * 8.0 * push)
			pen.group(far, 10.0)
			pen.ball(far, Vector3.ONE * (3.5 + i * 1.6) * push, Color(card["belly"], 0.95))
