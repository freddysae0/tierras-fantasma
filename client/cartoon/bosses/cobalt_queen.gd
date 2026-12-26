extends "res://cartoon/bosses/boss_parts.gd"
## The queen of the kobolds: a pear with a crown. Blue crystals grow on her head,
## on her back and on the staff she nails them into the floor with.


func body(_card: Dictionary) -> Vector2:
	return Vector2(66, 88)


func face(_card: Dictionary) -> Vector3:
	return Vector3(0, 61, 48)


func draw(p: CreaturePuppet, pen: PuppetPen, card: Dictionary) -> void:
	var t := now(p)
	var push := p._lunge()
	var skin: Color = card["color"]
	var belly: Color = card["belly"]
	var gown: Color = card["gown"]
	var waddle := sin(p._cycle()) * 3.0 if p.moving else 0.0
	var bob := absf(cos(p._cycle())) * 2.0 if p.moving else p.breath() * 0.6
	var hip := Vector3(waddle, 21.0 + bob * 0.5, 0)
	var chest := Vector3(-waddle * 0.3, 41.0 + bob, push * 5.0)
	pen.contact(Vector2(0, 0.5), Vector2(35, 16))
	var root := hip + Vector3(0, -8, -20)
	var wag := sin(t * 1.9) * 6.0
	pen.group(root, -6.0)
	pen.limb(root + Vector3(0, 2, 6), root + Vector3(wag * 0.3, -7, -10), root + Vector3(wag, -6, -24), 9.0, 2.0, skin)
	for side: float in [-1.0, 1.0]:
		var at := foot(p, side, 13.0, 7.0, 4.0) + Vector3(0, 3.2, 9)
		pen.group(at, -3.0)
		pen.ball(at, Vector3(8.0, 4.0, 10.0), skin)
		for i in 3:
			pen.ball(at + Vector3((i - 1) * 4.6, -1.2, 8.5), Vector3(1.7, 1.5, 2.6), card["claw"])
	pen.group(Vector3.ZERO)
	pen.ball(hip, Vector3(29.0 + p.breath() * 0.4, 19.5, 25.0), gown)
	pen.limb(hip, (hip + chest) / 2, chest, 24.0, 16.0, gown)
	pen.on_surface(hip + Vector3(0, 4, 0), Vector3(0, 0, 24.5), Vector2(15.0, 16.5), belly)
	for i in 3:  # the scales of her belly
		var at := pen.project(hip + Vector3(0, 13.0 - i * 8.0, 25))
		if cos(p._yaw) > 0.6:
			var half := (9.0 + i * 1.5) * cos(p._yaw)
			pen.flat_limb(at + Vector2(-half, -1), at + Vector2(0, 3), at + Vector2(half, -1), 0.7, 0.7, belly.darkened(0.22), false, false)
	for spot: Vector3 in [Vector3(-23, 3, 12), Vector3(23, -2, 12), Vector3(-25, -6, -6), Vector3(25, 5, -6), Vector3(-10, 0, -24), Vector3(11, 5, -23)]:
		pen.on_surface(hip, spot, Vector2(2.2, 3.0), card["crystal"], 0.4, true)
	for i in 4:  # her back is a vein of ore
		var a := (i - 1.5) * 0.62
		var from := chest + Vector3(sin(a) * 13.0, -4.0 + cos(a) * 6.0, -11.0)
		pen.group(from, -2.0)
		_crystal(pen, from, Vector3(sin(a) * 14.0, 15.0 - absf(a) * 5.0, -12.0), 4.6, card)
	_arms(p, pen, card, chest, push)
	# A collar of fur, from somebody who dug too close.
	var neck := chest + Vector3(0, 9.5, 1.0 + push)
	pen.group(neck, 3.0)
	for i in 7:
		var a := TAU * i / 7.0
		pen.ball(neck + Vector3(sin(a) * 13.0, 0, cos(a) * 10.0), Vector3(6.4, 5.4, 6.4), card["fur"], cos(a) > 0.0)
	_head(p, pen, card, neck + Vector3(0, 13.0 + p.breath() * 0.4, 3.0 + push * 4.0), push)


## A shard: a thick root that ends in a point, with its bright face.
static func _crystal(pen: PuppetPen, from: Vector3, way: Vector3, thick: float, card: Dictionary) -> void:
	pen.limb(from, from + way * 0.45, from + way, thick, 0.7, card["crystal"])
	pen.limb(from + Vector3(-thick * 0.3, 0, 0.6), from + way * 0.4 + Vector3(-thick * 0.25, 0, 0.6), from + way * 0.78, thick * 0.32, 0.4, card["shine"], false, false)


func _arms(p: CreaturePuppet, pen: PuppetPen, card: Dictionary, chest: Vector3, push: float) -> void:
	var skin: Color = card["color"]
	for side: float in [-1.0, 1.0]:
		var from := chest + Vector3(side * 15.0, 3, 1)
		var swing := sin(p._cycle() + side) * 3.0 if p.moving else p.breath() * 0.6
		var hand := from + Vector3(side * 15.0, -14.0 + swing, 11.0)
		if side > 0.0:  # the staff goes up, and comes down on the floor
			hand += Vector3(0, -push * 11.0 if push > 0.0 else -push * 17.0, maxf(push, 0.0) * 12.0)
			var foot_at := hand + Vector3(1.0, -21.0, 3.0 + maxf(push, 0.0) * 7.0)
			foot_at.y = maxf(foot_at.y, 1.5)
			var top := hand + (hand - foot_at).normalized() * 25.0
			arm_group(pen, from, 9.0)
			pen.limb(foot_at, hand, top, 2.0, 2.6, card["wood"])
			_crystal(pen, top + Vector3(-1, -1, 0), Vector3(-8, 9, 0), 3.4, card)
			_crystal(pen, top + Vector3(1, -1, 0), Vector3(8, 9, 0), 3.4, card)
			_crystal(pen, top, Vector3(0, 18, 0), 5.0, card)
			if not is_dead(p):
				pen.glow(pen.project(top + Vector3(0, 6, 0)), Vector2.ONE * (18.0 + absf(push) * 12.0), Color(card["shine"], 0.35))
		else:
			hand += Vector3(side * 3.0, absf(push) * 8.0, push * 6.0)
		arm_group(pen, from, 10.0)
		pen.limb(from, from + Vector3(side * 13, -6, 1), hand, 7.4, 4.6, skin)
		pen.ball(hand, Vector3(5.8, 5.4, 5.8), skin)
		pen.ball(from + Vector3(side, 1, 0), Vector3(8.6, 8.0, 8.4), card["gown"])


func _head(p: CreaturePuppet, pen: PuppetPen, card: Dictionary, head: Vector3, push: float) -> void:
	var skin: Color = card["color"]
	var bite := p._bite()
	for side: float in [-1.0, 1.0]:  # ears like sails, with a ring
		var root := head + Vector3(side * 13.0, 3, -2)
		pen.group(root, 1.0 if pen.depth_of(root - head) > -3.0 else -4.0)
		var tip := root + Vector3(side * 19.0, 9.0 + p.breath() - absf(push) * 5.0, -5)
		pen.limb(root, root + Vector3(side * 9, 0, -1), tip, 7.0, 0.9, skin)
		pen.limb(root + Vector3(side * 2, 0, 1.0), root + Vector3(side * 9, 0.5, 0), root.lerp(tip, 0.75) + Vector3(0, 0, 0.6), 3.6, 0.6, card["inner"], false, false)
		pen.ball(root + Vector3(side * 8, -5.5, 0.5), Vector3(2.2, 3.0, 1.4), card["gold"])
	pen.group(head, 4.0)
	pen.ball(head, Vector3(16.5, 14.0, 14.0), skin)
	var nose := head + Vector3(0, -4.2, 21.0)
	pen.group(head + Vector3(0, 0, 9), 5.0)
	if bite > 0.05:
		pen.limb(head + Vector3(0, -7, 8), head + Vector3(0, -8 - bite * 5, 13), nose + Vector3(0, -4.0 - bite * 7.0, -4), 7.0, 4.4, MOUTH)
	pen.limb(head + Vector3(0, -4.5, 8), head + Vector3(0, -4, 14), nose, 9.0, 5.8, card["belly"])
	pen.on_surface(nose, Vector3(0, 3.4, 4.6), Vector2(3.4, 2.5), card["nose"], 0.0, true)
	for side: float in [-1.0, 1.0]:
		if pen.depth_of(Vector3.BACK) > -0.2:
			var gum := nose + Vector3(side * 4.4, -3.4, -4.5)
			pen.limb(gum, gum + Vector3(0, -2, 0), gum + Vector3(side * 0.6, -5.5, 0.5), 1.8, 0.5, Color("fff6dc"))
		var at := Vector3(side * 7.0, 4.0, 11.0)
		pen.on_surface(head, at + Vector3(0, 0.6, 0), Vector2(6.0, 6.2), card["paint"])
		p.eye(pen, head, at, Vector2(4.6, 5.0), card["eyes"])
		if p.action.kind != UnitAction.Kind.DEATH and not p.blinking():  # heavy lids: she looks down on you
			pen.on_surface(head, at + Vector3(0, 3.6, 0.8), Vector2(5.0, 2.3), card["paint"], side * 0.2)
	var crown := head + Vector3(0, 13.5, -1.5)
	for i in 7:
		var a := TAU * (i + 0.5) / 7.0
		var out := Vector3(sin(a), 0, cos(a))
		pen.group(crown + out * 11.0, 6.0)
		var tall := 21.0 if i % 3 == 0 else (15.0 if i % 3 == 1 else 18.0)
		_crystal(pen, crown + out * Vector3(11.0, 0, 9.5), out * 6.0 + Vector3(0, tall, 0), 4.4, card)
	pen.group(crown, 14.0)
	var left := pen.project(crown + Vector3(0, -0.5, 0))
	pen.flat_limb(left + Vector2(-13.5, -1.5), left + Vector2(0, 9.5), left + Vector2(13.5, -1.5), 2.7, 2.7, card["gold"])
