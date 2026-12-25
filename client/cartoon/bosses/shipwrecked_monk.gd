extends "res://cartoon/bosses/boss_parts.gd"
## The monks who said mass on the back of a whale and are still at it. "who" is
## the "abbot" (a crozier and the bell that he does not stop ringing), the
## "healer" (short and wide, with his pot) or the "blesser" (thin, behind a
## candle, with the light of a saint that nobody has lit).


func body(card: Dictionary) -> Vector2:
	match String(card["who"]):
		"healer": return Vector2(48, 58)
		"blesser": return Vector2(34, 82)
	return Vector2(44, 90)


func face(card: Dictionary) -> Vector3:
	match String(card["who"]):
		"healer": return Vector3(0, 45, 38)
		"blesser": return Vector3(0, 68, 40)
	return Vector3(0, 66, 44)


func draw(p: CreaturePuppet, pen: PuppetPen, card: Dictionary) -> void:
	var who: String = card["who"]
	var push := p._lunge()
	var glide := sin(p._cycle()) * 2.0 if p.moving else 0.0
	var high: float = {"healer": 27.0, "blesser": 47.0}.get(who, 43.0)
	var narrow: float = {"healer": 16.0, "blesser": 9.5}.get(who, 13.0)
	var wide: Vector3 = {"healer": Vector3(23, 9.5, 19), "blesser": Vector3(14.5, 8, 12.5)}.get(who, Vector3(20, 9, 16.5))
	var hem := Vector3(glide * 0.4, wide.y, 0)
	var chest := Vector3(glide, high + p.breath() * 0.6, push * 5.0)
	pen.contact(Vector2(0, 0.5), Vector2(wide.x + 4.0, wide.z * 0.5 + 3.0))
	pen.group(Vector3.ZERO)
	robe(pen, chest, hem, narrow, wide, card["color"])
	_sea_life(p, pen, card, hem, wide)
	match who:
		"healer": _healer(p, pen, card, chest, push)
		"blesser": _blesser(p, pen, card, chest, push)
		_: _abbot(p, pen, card, chest, hem, push)


## Years inside a whale: barnacles and weed on the habit.
func _sea_life(p: CreaturePuppet, pen: PuppetPen, card: Dictionary, hem: Vector3, wide: Vector3) -> void:
	for i in 5:
		var a := TAU * i / 5.0 + 0.5
		var out := Vector3(sin(a) * wide.x * 0.93, 1.0 + (i % 2) * 5.0, cos(a) * wide.z * 0.93)
		if i % 2 == 0:
			pen.on_surface(hem, out, Vector2(2.8, 2.6), Color("efe6d2"), 0.0, true)
			pen.on_surface(hem, out * 1.02, Vector2(1.1, 1.0), PuppetPen.INK)
		elif pen.depth_of(out) > 2.0:
			var at := hem + out
			pen.limb(at, at + Vector3(1, -3, 1), at + Vector3(sin(now(p) * 1.6 + i) * 1.5, -7, 0), 2.2, 0.8, card["weed"], true, false)


func _sleeve(pen: PuppetPen, card: Dictionary, from: Vector3, side: float, hand: Vector3, thick: float) -> void:
	arm_group(pen, from, 11.0)
	pen.ball(hand, Vector3.ONE * 4.2, card["skin"])
	pen.limb(from, (from + hand) / 2 + Vector3(side * 7.0, -5, 1), hand.lerp(from, 0.18), thick, thick * 1.15, card["color"])


## A drowned face with a kind look: they do not know.
func _face(p: CreaturePuppet, pen: PuppetPen, card: Dictionary, head: Vector3, big: float, sad: float) -> void:
	var skin: Color = card["skin"]
	var hair: Color = card["hair"]
	pen.group(head, 4.0)
	pen.ball(head + Vector3(0, 0.6, -1.6), Vector3(12.8, 10.6, 11.4) * big, hair)
	for side: float in [-1.0, 1.0]:
		pen.ball(head + Vector3(side * 11.6, -1.5, 0) * big, Vector3(2.8, 3.6, 2.4) * big, skin)
	if cos(p._yaw) > -0.2:
		pen.ball(head + Vector3(0, -0.8, 1.6) * big, Vector3(11.0, 10.4, 10.2) * big, skin, true, false)
	for side: float in [-1.0, 1.0]:
		var at := Vector3(side * 4.5, 4.0, 10.6) * big
		pen.on_surface(head, at + Vector3(0, -1.2, -0.2), Vector2(4.3, 4.6) * big, skin.darkened(0.28))
		p.eye(pen, head, at, Vector2(3.7, 4.4) * big, card["eyes"])
		brow(pen, head, at + Vector3(0, 5.0 * big, 0), side, 3.4, -sad + absf(p._lunge()) * 1.5, 1.4, hair)
	pen.on_surface(head, Vector3(0, 0.4, 11.8) * big, Vector2(2.2, 2.0), skin.lerp(Color("5a8fb0"), 0.4), 0.0, true)


func _beard(p: CreaturePuppet, pen: PuppetPen, card: Dictionary, head: Vector3, long: float, wide: float) -> void:
	if pen.depth_of(Vector3.BACK) < -0.3:
		return
	var chin := head + Vector3(0, -7.6, 7.0)
	var blown := sin(now(p) * 1.5) * 1.2
	pen.group(chin, 6.0)
	for i in 3:
		var a := i - 1.0
		pen.limb(chin + Vector3(a * wide * 0.6, 0.5, -absf(a) * 2.0), chin + Vector3(a * wide * 0.7, -long * 0.5, 3), chin + Vector3(a * wide * 0.45 + blown, -long + absf(a) * long * 0.25, 2.5), wide * 0.55, 1.0, card["hair"])
	mouth(pen, head, Vector3(0, -5.4, 11.6), 2.8, 0.6, 0.3 + p._bite() * 0.8)


func _abbot(p: CreaturePuppet, pen: PuppetPen, card: Dictionary, chest: Vector3, hem: Vector3, push: float) -> void:
	var cope: Color = card["cope"]
	var gold: Color = card["gold"]
	# A cope open in front, with its gold border.
	pen.group(Vector3(0, 0, -1), -1.0)
	pen.limb(chest + Vector3(0, 1, -2), (chest + hem) / 2 + Vector3(0, 0, -5), hem + Vector3(0, 5, -4), 15.5, 21.5, cope)
	pen.group(chest, 2.0)
	pen.ball(chest + Vector3(0, 3.5, 0), Vector3(17.0, 9.0, 13.5), cope)
	pen.on_surface(chest + Vector3(0, 2, 0), Vector3(0, 0, 13.5), Vector2(3.6, 3.6), gold, 0.0, true)
	var head := chest + Vector3(0, 19.0 + p.breath() * 0.4, 3.0 + push * 2.0)
	_face(p, pen, card, head, 1.1, 1.4)
	_beard(p, pen, card, head, 15.0, 8.0)
	var miter := head + Vector3(0, 14.0, -1.5)
	pen.group(miter, 8.0)
	pen.limb(miter, miter + Vector3(0, 9, 0), miter + Vector3(0, 18.0, 0), 11.0, 2.2, card["color"])
	var band := pen.project(miter + Vector3(0, -1.5, 0))
	pen.flat_limb(band + Vector2(-11.0, -1), band + Vector2(0, 6.0 * signf(cos(p._yaw) + 0.3)), band + Vector2(11.0, -1), 2.1, 2.1, gold, false, false)
	if absf(cos(p._yaw)) > 0.3:
		var cross := band + Vector2(0, -9.0)
		pen.flat_limb(cross + Vector2(0, -6), cross, cross + Vector2(0, 6), 1.3, 1.3, gold, false, false)
		pen.flat_limb(cross + Vector2(-3.8, -1.5), cross + Vector2(0, -1.5), cross + Vector2(3.8, -1.5), 1.3, 1.3, gold, false, false)
	# The crozier in one hand...
	var staff := chest + Vector3(-25.0, -10.0, 4.0)
	pen.group(staff, 9.0 if pen.depth_of(staff - chest) > -8.0 else -14.0)
	pen.limb(Vector3(staff.x - 1.0, 1.5, staff.z), staff, staff + Vector3(0, 38, -1), 1.9, 1.9, card["wood"])
	var hook := staff + Vector3(0, 38, -1)
	pen.limb(hook, hook + Vector3(-1, 15, 0), hook + Vector3(9, 11, 0), 2.6, 2.5, gold)
	pen.limb(hook + Vector3(9, 11, 0), hook + Vector3(14, 3, 0), hook + Vector3(6, 3.5, 0), 2.5, 1.7, gold)
	_sleeve(pen, card, chest + Vector3(-13.5, 4, 1), -1.0, staff + Vector3(0, 2, 1), 6.2)
	# ...and in the other the bell, which he swings with all his faith.
	var swing := push * 0.9 if push != 0.0 else sin(now(p) * 2.4) * 0.22
	var hand := chest + Vector3(21.0, -1.0 - minf(push, 0.0) * 12.0, 12.0 + maxf(push, 0.0) * 9.0)
	var hang := Vector3(sin(swing) * 0.7, -cos(swing), sin(swing) * 0.7)
	var lip := hand + hang * 21.0
	pen.group(lip, 12.0 if pen.depth_of(hand - chest) > -8.0 else -14.0)
	pen.ball(lip + hang * 4.0 - Vector3(sin(swing * 1.6) * 3.0, 0, 0), Vector3.ONE * 3.0, card["wood"])
	pen.limb(hand + hang * 5.0, hand + hang * 13.0, lip, 5.4, 10.0, gold)
	pen.ball(lip + hang * 3.0, Vector3(12.4, 3.6, 11.0), gold)
	pen.limb(hand + hang * 8.0 + Vector3(-3.5, 0, 6), hand + hang * 13.0 + Vector3(-4.6, 0, 7), lip + Vector3(-6.4, 0, 8), 0.9, 1.5, Color("fff3c0"), false, false)
	_sleeve(pen, card, chest + Vector3(13.5, 4, 1), 1.0, hand, 6.2)
	if push > 0.1:  # the ring of the bell can be seen
		var at := pen.project(lip)
		pen.group(lip, 16.0)
		for side: float in [-1.0, 1.0]:
			for i in 2:
				var far := 17.0 + i * 8.0 * push
				pen.flat_limb(at + Vector2(side * far, -9 - i * 2), at + Vector2(side * (far + 5.0), 0), at + Vector2(side * far, 9 + i * 2), 1.3, 1.3, gold, false, true)


func _healer(p: CreaturePuppet, pen: PuppetPen, card: Dictionary, chest: Vector3, push: float) -> void:
	var t := now(p)
	pen.group(Vector3.ZERO, 0.2)
	pen.ball(chest + Vector3(0, -3, 0), Vector3(19.5, 14.0 + p.breath() * 0.3, 16.5), card["color"])
	pen.on_surface(chest + Vector3(0, -5, 0), Vector3(0, -3, 16), Vector2(11, 12), card["apron"])
	var head := chest + Vector3(0, 20.0 + p.breath() * 0.4, 1.0 + push * 2.0)
	pen.group(head + Vector3(0, -6, -3), 2.0)
	pen.ball(head + Vector3(0, -7, -4), Vector3(14.5, 6.5, 11.0), card["color"])
	_face(p, pen, card, head, 1.08, 0.8)
	mouth(pen, head, Vector3(0, -3.4, 11.2), 3.8, 1.6, p._bite() * 0.7)
	for side: float in [-1.0, 1.0]:
		pen.on_surface(head, Vector3(side * 8.2, -0.8, 9.0), Vector2(2.2, 1.5), Color("f0a08a", 0.75))
	# The pot of broth that mends what is already dead.
	var pot := chest + Vector3(0, -12.0 + absf(push) * 7.0, 21.0 + push * 7.0)
	pen.group(pot, 5.0)
	pen.ball(pot, Vector3(13.0, 9.6, 11.0), card["iron"])
	pen.ball(pot + Vector3(0, 7.4, 0), Vector3(12.6, 2.9, 10.6), card["iron"])
	pen.ball(pot + Vector3(0, 8.4, 0), Vector3(10.0, 1.9, 8.2), card["broth"], false, false)
	pen.on_surface(pot, Vector3(-7, 1, 8), Vector2(1.6, 3.2), Color(1, 1, 1, 0.45), 0.4)
	for i in 3:
		var up := fmod(t * 0.5 + i * 0.33, 1.0)
		var steam := pot + Vector3((i - 1) * 9.0 + sin(t * 2.0 + i * 2.0) * 2.0, 9.0 + up * 13.0 * (1.0 + absf(push)), 0)
		if not is_dead(p):
			pen.ball(steam, Vector3.ONE * (3.0 * sin(PI * up) + 0.3), card["broth"], false)
	if not is_dead(p):
		pen.glow(pen.project(pot + Vector3(0, 10, 0)), Vector2(24, 20) * (1.0 + absf(push) * 0.5), Color(card["broth"], 0.28))
	for side: float in [-1.0, 1.0]:
		var hand := pot + Vector3(side * 13.0, 2.5, 0)
		_sleeve(pen, card, chest + Vector3(side * 15.5, 3, 1), side, hand, 6.8)


func _blesser(p: CreaturePuppet, pen: PuppetPen, card: Dictionary, chest: Vector3, push: float) -> void:
	var t := now(p)
	var light: Color = card["light"]
	var head := chest + Vector3(0, 18.5 + p.breath() * 0.4, 3.0 + push * 2.0)
	# Behind his head, a plate of gold with its rays.
	var halo := head + Vector3(0, 4.0, -9.0)
	pen.group(halo, -2.0 if cos(p._yaw) > -0.2 else 8.0)
	for i in 10:
		var a := TAU * i / 10.0 + t * 0.25
		var out := Vector3(cos(a), sin(a), 0)
		pen.limb(halo + out * 14.0, halo + out * 18.0, halo + out * (23.0 + (i % 2) * 3.0 + absf(push) * 5.0), 2.2, 0.7, light)
	pen.ball(halo, Vector3(17.5, 17.5, 1.6), light)
	pen.ball(halo + Vector3(0, 0, 0.4 * signf(cos(p._yaw))), Vector3(13.5, 13.5, 1.2), light.lightened(0.45), false, false)
	if not is_dead(p):
		pen.glow(pen.project(halo), Vector2.ONE * (36.0 + absf(push) * 14.0), Color(light, 0.17))
	# The stole.
	if cos(p._yaw) > 0.3:
		for side: float in [-1.0, 1.0]:
			pen.group(chest, 1.0)
			pen.limb(chest + Vector3(side * 6.0, 6, 9), chest + Vector3(side * 4.0, -10, 12), chest + Vector3(side * 5.0, -25, 13), 2.7, 3.2, card["cope"])
	_face(p, pen, card, head, 1.02, 2.0)
	_beard(p, pen, card, head, 25.0, 6.0)
	for side: float in [-1.0, 1.0]:
		var hand := chest + Vector3(side * 13.0, -5, 13)
		if side > 0.0:  # the candle, that he lifts to bless
			hand += Vector3(absf(push) * 7.0, absf(push) * 11.0, push * 12.0)
			pen.group(hand, 10.0 if pen.depth_of(hand - chest) > -8.0 else -14.0)
			pen.limb(hand + Vector3(0, -8, 0), hand, hand + Vector3(0, 15, 0), 3.0, 2.8, Color("fff3d6"))
			pen.ball(hand + Vector3(0, -4, 0), Vector3(6.5, 1.9, 6.0), card["gold"])
			if not is_dead(p):
				var flame := hand + Vector3(0, 19.5, 0)
				pen.limb(flame, flame + Vector3(sin(t * 9.0), 3, 0), flame + Vector3(sin(t * 9.0) * 1.6, 9.0 + absf(push) * 7.0, 0), 3.3, 0.6, Color("ffb03a"))
				pen.ball(flame, Vector3(1.6, 2.3, 1.6), Color("fff8d0"), false, false)
				pen.glow(pen.project(flame), Vector2.ONE * (15.0 + absf(push) * 12.0), Color("ffd86a", 0.45))
		else:  # two fingers up
			hand = chest + Vector3(-15.0, 3.0 + absf(push) * 5.0, 12.0 + push * 5.0)
			pen.group(hand, 10.0 if pen.depth_of(hand - chest) > -8.0 else -14.0)
			for i in 2:
				pen.limb(hand, hand + Vector3(i * 2.6 - 1.3, 4, 0), hand + Vector3(i * 3.4 - 1.7, 8.5, 0), 1.7, 1.3, card["skin"])
		_sleeve(pen, card, chest + Vector3(side * 9.0, 4, 1), side, hand, 4.8)
