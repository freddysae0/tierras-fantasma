extends "res://cartoon/bosses/boss_parts.gd"
## The prior who scrapes islands off the maps: a very tall habit, a cowl that ends
## in a point, and the half-moon knife of those who make parchment, as big as he is.


func body(_card: Dictionary) -> Vector2:
	return Vector2(44, 92)


func face(_card: Dictionary) -> Vector3:
	return Vector3(0, 70, 38)


func draw(p: CreaturePuppet, pen: PuppetPen, card: Dictionary) -> void:
	var push := p._lunge()
	var cloth: Color = card["color"]
	var over: Color = card["over"]
	var glide := sin(p._cycle()) * 1.6 if p.moving else 0.0
	var hem := Vector3(glide * 0.4, 9.0, 0)
	var chest := Vector3(glide, 49.0 + p.breath() * 0.7, push * 7.0)
	pen.contact(Vector2(0, 0.5), Vector2(23, 10))
	pen.group(Vector3.ZERO)
	robe(pen, chest, hem, 11.5, Vector3(18.5, 9.0, 15.5), cloth)
	for i in 4:  # dust of parchment on the hem
		var a := TAU * i / 4.0 + 0.6
		pen.on_surface(hem, Vector3(sin(a) * 17.0, -1.0, cos(a) * 14.5), Vector2(4.6, 3.2), card["dust"])
	# The scapular: a black strip in front and another behind.
	if absf(cos(p._yaw)) > 0.12:
		var out := Vector3(0, 0, signf(cos(p._yaw)))
		pen.limb(chest + out * 9.0 + Vector3(0, 2, 0), chest.lerp(hem, 0.5) + out * 14.0, hem + out * 15.0 + Vector3(0, 0, 0), 6.0 * absf(cos(p._yaw)), 7.6 * absf(cos(p._yaw)), over, false, false)
	pen.ball(chest + Vector3(0, 5, 0), Vector3(15.0, 7.0, 12.0), over)
	if cos(p._yaw) > 0.2:  # an island on a chain: the only one he has kept
		var pin := chest + Vector3(0, -9, 14)
		pen.group(pin, 1.0)
		pen.ball(pin, Vector3(4.4, 3.8, 1.8), card["gold"])
		pen.on_surface(pin, Vector3(0, 0, 2), Vector2(2.2, 1.4), cloth, 0.3)
	_head(p, pen, card, chest + Vector3(0, 21.0 + p.breath() * 0.3, 3.0 + push * 5.0), push)
	_knife(p, pen, card, chest, push)


func _knife(p: CreaturePuppet, pen: PuppetPen, card: Dictionary, chest: Vector3, push: float) -> void:
	var iron: Color = card["iron"]
	# At rest, upright at his side; he lifts it and scrapes the floor with it.
	var grip := chest + Vector3(25.0, -17.0 + p.breath() * 0.5, 13.0)
	var way := Vector3(0.24, 1.0, 0.05)
	if push < 0.0:
		grip += Vector3(4, 10, -2) * -push
		way = way.lerp(Vector3(0.5, 0.95, -0.7), -push)
	elif push > 0.0:
		grip += Vector3(-19, -3, 12) * push
		way = way.lerp(Vector3(0.1, -0.62, 0.95), push)
	way = way.normalized()
	var across := Vector3(1, 0, 0) if push > 0.3 else Vector3(1, -way.x, 0).normalized()
	var butt := grip - way * minf(28.0, (grip.y - 1.0) / maxf(way.y, 0.05) if way.y > 0.05 else 22.0)
	var top := grip + way * 32.0
	pen.group(grip, 10.0 if pen.depth_of(grip - chest) > -10.0 else -14.0)
	pen.limb(butt, grip, top, 2.3, 2.6, card["wood"])
	# The half moon: two horns that start thick and end in nothing.
	var bow := top + way * 12.0
	for side: float in [-1.0, 1.0]:
		pen.limb(bow, bow + across * side * 15.0 + way * 1.5, bow + across * side * 26.0 - way * 13.0, 8.6, 0.7, iron)
	pen.limb(top - way * 1.0, top + way * 4.0, bow - way * 3.0, 3.4, 4.6, card["gold"])
	for side: float in [-1.0, 1.0]:  # its edge, just sharpened
		pen.limb(bow + way * 5.4, bow + across * side * 14.0 + way * 7.6, bow + across * side * 25.0 - way * 9.0, 1.5, 0.5, card["edge"], false, false)
	for side: float in [-1.0, 1.0]:
		var from := chest + Vector3(side * 11.5, 3, 1)
		var hand := grip + way * (4.0 if side > 0.0 else -7.0)
		if side < 0.0 and push == 0.0:  # the other hand waits inside the sleeve
			hand = chest + Vector3(-7, -14, 13)
		arm_group(pen, from, 11.0)
		pen.ball(hand, Vector3(4.2, 4.0, 4.2), card["skin"])
		var cuff := hand.lerp(from, 0.16)
		pen.limb(from, (from + hand) / 2 + Vector3(side * 7, -6, 2), cuff, 5.6, 6.6, card["color"])


func _head(p: CreaturePuppet, pen: PuppetPen, card: Dictionary, head: Vector3, push: float) -> void:
	var cowl: Color = card["over"]
	var skin: Color = card["skin"]
	pen.group(head, 9.0)
	pen.limb(head + Vector3(0, 5, -2), head + Vector3(0, 19, -4), head + Vector3(0, 23, -17), 11.0, 0.9, cowl)
	pen.ball(head, Vector3(13.6, 13.6, 12.6), cowl)
	if seen(pen, Vector3.BACK) > 0.0:
		pen.on_surface(head, Vector3(0, 2.6, 11.0), Vector2(10.6, 11.2), skin.darkened(0.45), 0.0, true)
		pen.on_surface(head, Vector3(0, 1.4, 11.6), Vector2(9.2, 9.6), skin)
	for side: float in [-1.0, 1.0]:
		var at := Vector3(side * 4.3, 3.6, 11.6)
		pen.on_surface(head, at + Vector3(0, -0.8, 0), Vector2(4.3, 4.7), skin.darkened(0.25))
		p.eye(pen, head, at, Vector2(3.6, 4.0), card["eyes"])
		brow(pen, head, at + Vector3(0, 5.0, 0.4), side, 3.6, 1.7 + absf(push), 1.5, Color("f2ede4"))
	if pen.depth_of(Vector3.BACK) > -0.2:  # a nose to look over
		var nose := head + Vector3(0, 2.0, 11.5)
		pen.limb(nose, nose + Vector3(0, -0.5, 5), nose + Vector3(0, -5.0, 5.0), 1.6, 1.9, skin)
	mouth(pen, head, Vector3(0, -5.0, 11.0), 3.4, -1.3, p._bite() * 0.9)
