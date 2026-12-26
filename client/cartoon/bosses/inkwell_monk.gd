extends "res://cartoon/bosses/boss_parts.gd"
## The monk of the inkwell: round, tonsured, with the habit drunk on ink up to
## the waist and an inkwell as big as himself, that he tips over whoever comes.


func body(_card: Dictionary) -> Vector2:
	return Vector2(56, 68)


func face(_card: Dictionary) -> Vector3:
	return Vector3(0, 54, 38)


func draw(p: CreaturePuppet, pen: PuppetPen, card: Dictionary) -> void:
	var t := now(p)
	var push := p._lunge()
	var cloth: Color = card["color"]
	var ink: Color = card["ink"]
	var sway := sin(p._cycle()) * 2.4 if p.moving else 0.0
	var bob := absf(cos(p._cycle())) * 1.8 if p.moving else p.breath() * 0.5
	var hem := Vector3(sway * 0.5, 10.5, 0)
	var chest := Vector3(sway, 33.0 + bob, push * 4.0)
	pen.contact(Vector2(0, 0.5), Vector2(29, 13))
	if not is_dead(p):
		pen.group(Vector3.ZERO, -60.0)
		pen.ellipse(Vector2(1, 3), Vector2(31, 12), Color(ink, 0.8))
		pen.ellipse(Vector2(-27, 8), Vector2(6, 3), Color(ink, 0.8))
		pen.ellipse(Vector2(29, -3), Vector2(5, 2.5), Color(ink, 0.8))
	pen.group(Vector3.ZERO)
	robe(pen, chest, hem, 16.0, Vector3(24.0, 11.0, 20.0), cloth)
	pen.ball(chest + Vector3(0, -4, 0), Vector3(20.5, 15.0 + p.breath() * 0.3, 17.5), cloth)
	# The ink climbs by itself: a dark hem with tongues.
	pen.ball(hem + Vector3(0, -1.6, 0), Vector3(24.2, 13.0, 20.2), ink, false, false)
	for i in 10:
		var a := TAU * i / 10.0
		var out := Vector3(sin(a) * 21.5, 0, cos(a) * 18.0)
		if pen.depth_of(out) > 1.0:
			var up := 15.0 + 9.0 * absf(sin(i * 2.3))
			pen.limb(hem + out + Vector3(0, 1, 0), hem + out * 0.98 + Vector3(0, up * 0.5, 0), hem + out * 0.88 + Vector3(0, up + 2.0, 0), 6.0, 1.6, ink, false, false)
	var rope := pen.project(chest + Vector3(0, -9, 0))
	var half := pen.flat_radii(Vector3(20.5, 1, 17.5)).x
	var front := signf(cos(p._yaw) + 0.3)
	pen.flat_limb(rope + Vector2(-half, -1), rope + Vector2(0, 10.0 * front), rope + Vector2(half, -1), 1.6, 1.6, card["rope"], false, false)
	_head(p, pen, card, chest + Vector3(0, 21.0 + p.breath() * 0.4, 2.0 + push * 3.0), push)
	_inkwell(p, pen, card, chest, push, t)


func _inkwell(p: CreaturePuppet, pen: PuppetPen, card: Dictionary, chest: Vector3, push: float, t: float) -> void:
	var glass: Color = card["glass"]
	var ink: Color = card["ink"]
	var cloth: Color = card["color"]
	# Held against his belly; up over his head first, and then upside down.
	var pour := maxf(push, 0.0)
	var base := chest + Vector3(0, -13.0 - minf(push, 0.0) * 15.0 + pour * 12.0, 21.0 + pour * 8.0)
	var axis := Vector3(sin(t * 1.6) * 0.05, cos(pour * 1.9), sin(pour * 1.9)).normalized()
	pen.group(base, 5.0)
	pen.ball(base, Vector3(14.0, 11.5, 12.0), glass)
	pen.limb(base, base + axis * 6.0, base + axis * 13.0, 9.5, 6.4, glass)
	pen.on_surface(base, Vector3(0, 5.5, 8.5), Vector2(5.8, 4.4), card["label"], 0.0, true)
	pen.on_surface(base, Vector3(-9.6, 5.5, 7.0), Vector2(1.6, 3.4), Color(1, 1, 1, 0.8), 0.5)
	pen.ball(base + axis * 15.5, Vector3(8.4, 3.0, 8.4) if pour < 0.4 else Vector3(8.4, 7.6, 3.0), glass)
	pen.ball(base + axis * 16.8, Vector3(5.8, 1.8, 5.8) if pour < 0.4 else Vector3(5.8, 5.2, 1.8), ink, false, false)
	if pour > 0.1:
		var lip := base + axis * 14.0
		var far := Vector3(0, 3.0, lip.z + 24.0 * pour)
		pen.group(far, 8.0)
		pen.limb(lip, lip + Vector3(0, -2, 12.0), far, 4.5, 11.0 * pour, ink)
		for side: float in [-1.0, 1.0]:
			pen.ball(far + Vector3(side * 14.0, 4, -3), Vector3.ONE * 3.6 * pour, ink)
	elif not is_dead(p):
		drops(pen, t * 0.6, base + Vector3(7, -8, 5), maxf(base.y - 10.0, 3.0), 1.7, ink)
	for side: float in [-1.0, 1.0]:
		var from := chest + Vector3(side * 16.5, 5, 1)
		var hand := base + Vector3(side * 13.5, -1.5, 1.5)
		pen.group(hand, 7.0 if pen.depth_of(from) > -6.0 else -16.0)
		pen.ball(hand, Vector3(4.6, 4.4, 4.6), card["skin"])
		pen.limb(from, from + Vector3(side * 13, -8, 4), hand + Vector3(side * 1.5, 0, -2), 7.4, 6.2, cloth)
		pen.ball(hand + Vector3(side * 2.4, 0.4, -2.6), Vector3(6.3, 6.0, 5.0), ink, false, false)


func _head(p: CreaturePuppet, pen: PuppetPen, card: Dictionary, head: Vector3, push: float) -> void:
	var skin: Color = card["skin"]
	var hair: Color = card["hair"]
	var hood := head + Vector3(0, -8.5, -6)
	pen.group(hood, 1.0)
	pen.ball(hood, Vector3(15.5, 7.0, 11.0), card["color"])
	pen.group(head, 3.0)
	pen.ball(head + Vector3(0, 0.0, -1.6), Vector3(15.0, 9.4, 13.4), hair)
	for side: float in [-1.0, 1.0]:
		pen.ball(head + Vector3(side * 13.4, -2.0, 0), Vector3(3.0, 3.8, 2.6), skin)
	pen.ball(head + Vector3(0, 6.4, -0.6), Vector3(10.2, 6.6, 9.2), skin, false, false)
	pen.ball(head + Vector3(0, -1.6, 2.0), Vector3(12.4, 10.0, 10.8) * (1.0 if cos(p._yaw) > -0.2 else 0.01), skin, true, false)
	for side: float in [-1.0, 1.0]:
		p.eye(pen, head, Vector3(side * 4.9, 0.8, 11.6), Vector2(3.6, 4.2))
		brow(pen, head, Vector3(side * 5.0, 5.8, 11.4), side, 3.6, 0.8 + absf(push) * 1.8, 1.6, hair)
		pen.on_surface(head, Vector3(side * 8.0, -4.4, 10.2), Vector2(2.3, 1.5), Color("f0907a", 0.8))
	pen.on_surface(head, Vector3(0, -2.8, 13.4), Vector2(3.0, 2.5), skin.lerp(Color("e05a4a"), 0.3), 0.0, true)
	mouth(pen, head, Vector3(0, -7.4, 10.6), 3.4, 1.2 - absf(push) * 2.4, p._bite())
	# Ink on his lips: he wets the quill there. And the quill, behind the ear.
	pen.on_surface(head, Vector3(4.4, -8.4, 10.0), Vector2(1.6, 1.2), card["ink"])
	var ear := head + Vector3(13.0, 1.0, 1.0)
	pen.group(ear, 5.0 if pen.depth_of(ear - head) > -4.0 else -3.0)
	pen.limb(ear + Vector3(-1, -4, 6), ear + Vector3(1, 3, 0), ear + Vector3(5, 12, -8), 0.9, 0.9, card["label"])
	var middle := ear + Vector3(6, 13, -9)
	var tip := ear + Vector3(16, 27, -15)
	for i in 4:  # barbs, with a gap where he chews it
		var along := middle.lerp(tip, i * 0.22)
		for way: float in [-1.0, 1.0]:
			pen.limb(along, along + Vector3(way * 3.0, 3.5 - way * 1.5, 0), along + Vector3(way * (5.6 - i * 0.7) + 2.0, 7.5 - way * 3.0, -1), 2.6, 0.7, card["label"])
	pen.limb(ear + Vector3(3, 7, -4), middle, tip, 1.0, 0.8, card["rope"].darkened(0.15), false, false)
