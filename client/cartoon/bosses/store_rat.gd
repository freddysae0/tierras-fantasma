extends "res://cartoon/bosses/boss_parts.gd"
## The three rats of the storeroom, that share a head and little more: "shape_of"
## is "stout" (One-eye, on her hind legs), "round" (a ball that charges) or "lean"
## (all bones, taller than anybody).

const PINK := Color("f0a6a0")


func body(card: Dictionary) -> Vector2:
	match String(card["shape_of"]):
		"round": return Vector2(56, 48)
		"lean": return Vector2(28, 82)
	return Vector2(38, 60)


func face(card: Dictionary) -> Vector3:
	match String(card["shape_of"]):
		"round": return Vector3(0, 22, 40)
		"lean": return Vector3(0, 66, 34)
	return Vector3(0, 45, 40)


func draw(p: CreaturePuppet, pen: PuppetPen, card: Dictionary) -> void:
	if card["shape_of"] == "round":
		_round(p, pen, card)
	else:
		_upright(p, pen, card)


func _upright(p: CreaturePuppet, pen: PuppetPen, card: Dictionary) -> void:
	var lean: bool = card["shape_of"] == "lean"
	var t := now(p)
	var push := p._lunge()
	var fur: Color = card["color"]
	var fat := 6.4 if lean else 13.0
	var bob := absf(cos(p._cycle())) * 2.2 if p.moving else p.breath() * 0.7
	var hip := Vector3(0, 24.0 if lean else 16.0, -3.0) + Vector3(0, bob, 0)
	var chest := Vector3(sin(t * 1.3) * 0.6, 49.0 if lean else 31.0, 1.0 + push * 7.0) + Vector3(0, bob - maxf(push, 0.0) * 6.0, 0)
	pen.contact(Vector2(0, 0.5), Vector2(fat + 9.0, fat * 0.4 + 5.0))
	_tail(p, pen, hip + Vector3(0, -4, -fat * 0.7), 2.4 if lean else 3.2)
	for side: float in [-1.0, 1.0]:
		var at := foot(p, side, 6.0 if lean else 9.0, 8.0, 5.0) + Vector3(0, 2.4, 3)
		var top := hip + Vector3(side * fat * 0.55, -1, 0)
		pen.group(top, -1.0 if pen.depth_of(top) > -3.0 else -8.0)
		pen.limb(top, (top + at) / 2 + Vector3(side * 2, 2, 5.0 if lean else 3.0), at + Vector3(0, 1, -3), 4.0 if lean else 6.6, 2.2 if lean else 3.2, fur)
		pen.ball(at + Vector3(0, 0, 1.5), Vector3(3.4, 2.4, 7.0), PINK)
	pen.group(Vector3.ZERO)
	pen.ball(hip, Vector3(fat, fat * 0.95, fat * 0.92), fur)
	pen.limb(hip, (hip + chest) / 2 + Vector3(0, 0, -5), chest, fat * 0.86, fat * (1.12 if lean else 0.82), fur)
	if lean:
		pen.ball(chest, Vector3(8.4, 8.6, 7.6), fur)
		for i in 3:  # her ribs can be counted
			for side: float in [-1.0, 1.0]:
				pen.on_surface(chest, Vector3(side * 3.8, 1.5 - i * 4.2, 6.6), Vector2(3.0, 0.9), card["belly"], side * 0.35)
	else:
		pen.on_surface(hip, Vector3(0, 2.0, fat * 0.9), Vector2(fat * 0.68, fat * 0.8), card["belly"])
	for side: float in [-1.0, 1.0]:
		var from := chest + Vector3(side * fat * (1.1 if lean else 0.75), 1.5, 1)
		var swing := sin(p._cycle() + (PI if side > 0.0 else 0.0)) * 4.0 if p.moving else 0.0
		var hand := from + Vector3(side * 3.0, -16.0 if lean else -7.0, 11.0 + swing)
		if lean:  # she calls the others with her hands up, or claws from above
			hand = hand.lerp(from + Vector3(side * 13, 20, 4), maxf(-push, 0.0)) + Vector3(-side * 4, 2, 16) * maxf(push, 0.0)
		else:
			hand += Vector3(-side * 2, push * 5.0, absf(push) * 6.0)
		arm_group(pen, from, 6.0)
		pen.limb(from, from + Vector3(side * 7, -7, 1), hand, 2.8 if lean else 4.4, 1.9 if lean else 2.8, fur)
		for i in 3:
			var way := (i - 1) * 2.4
			pen.limb(hand, hand + Vector3(way * 0.7, 0, 2.5), hand + Vector3(way, -2.4, 4.8), 1.8, 0.8, PINK)
	var big := 8.6 if lean else 12.0
	var head := chest + (Vector3(0, 17.0, 5.0) if lean else Vector3(0, 13.5, 5.5)) + Vector3(0, p.breath() * 0.4, push * 3.0)
	if lean:
		pen.group(head, 1.0)
		pen.limb(chest + Vector3(0, 4, 0), chest + Vector3(0, 12, -3), head, 4.4, 3.8, fur)
	_head(p, pen, card, head, big)


func _round(p: CreaturePuppet, pen: PuppetPen, card: Dictionary) -> void:
	var fur: Color = card["color"]
	var push := p._lunge()
	var roll := sin(p._cycle()) * 2.0 if p.moving else 0.0
	var bob := absf(cos(p._cycle())) * 2.4 if p.moving else p.breath() * 0.6
	# She draws back, then all that weight comes at once.
	var center := Vector3(roll, 22.0 + bob + push * 1.5, push * 13.0 - 3.0)
	var long := 1.0 + push * 0.14
	pen.contact(Vector2(0, 0.5), Vector2(29, 14))
	_tail(p, pen, center + Vector3(0, -6, -20), 3.0)
	for end: float in [-1.0, 1.0]:
		for side: float in [-1.0, 1.0]:
			var at := foot(p, side * end, 0.0, 5.0, 3.5) + Vector3(side * 14.0, 2.6, end * 12.0 + push * 4.0)
			pen.group(at, -4.0)
			pen.limb(at + Vector3(0, 9, -1), at + Vector3(0, 5, 0), at, 5.5, 4.0, fur)
			pen.ball(at + Vector3(0, 0, 2), Vector3(4.2, 2.7, 5.4), PINK)
	pen.group(Vector3.ZERO)
	pen.ball(center, Vector3(27.0 / sqrt(long), 21.0 / sqrt(long) - p.breath() * 0.3, 25.0 * long), fur)
	pen.on_surface(center, Vector3(0, -8, 22), Vector2(18, 11), card["belly"])
	for spot: Vector3 in [Vector3(-15, 12, -12), Vector3(9, 14, -14), Vector3(20, 3, -8), Vector3(-22, 0, -4)]:
		pen.on_surface(center, spot, Vector2(4.4, 3.2), card["patch_of_fur"], 0.3)
	var head := center + Vector3(0, -1.0 + p.breath() * 0.4, 21.0 * long)
	for side: float in [-1.0, 1.0]:  # cheeks with a week of biscuits inside
		var cheek := head + Vector3(side * 9.5, -5.5, 2.0)
		pen.group(cheek, 1.0)
		pen.ball(cheek, Vector3(8.0, 7.2, 7.4) * (1.0 + p.breath() * 0.03), card["belly"])
	_head(p, pen, card, head, 11.0)
	if cos(p._yaw) > 0.1:
		for i in 3:
			pen.on_surface(head, Vector3(-9 + i * 9.5, -11.0 - (i % 2) * 2.0, 9.0), Vector2(1.3, 1.1), card["crumbs"], 0.0, true)


func _tail(p: CreaturePuppet, pen: PuppetPen, root: Vector3, thick: float) -> void:
	var wag := sin(p._cycle() if p.moving else now(p) * 2.1) * 7.0
	var middle := root + Vector3(wag * 0.6, -7.0, -13)
	middle.y = maxf(middle.y, 3.0)
	pen.group(root, -4.0)
	pen.limb(root, root + Vector3(0, -8, -6), middle, thick, thick * 0.72, PINK)
	pen.limb(middle, middle + Vector3(wag * 0.4, 1, -7), middle + Vector3(-wag, 7, -14), thick * 0.72, 0.7, PINK)


## Big ears, a snout with its teeth and, on one of them, a patch.
func _head(p: CreaturePuppet, pen: PuppetPen, card: Dictionary, head: Vector3, big: float) -> void:
	var fur: Color = card["color"]
	var bite := p._bite()
	var one_eye: bool = card.get("one_eye", false)
	var lean: bool = card["shape_of"] == "lean"
	var ear: float = card["ear"]
	var twitch := maxf(0.0, sin(now(p) * 1.7) - 0.9) * 10.0
	for side: float in [-1.0, 1.0]:
		var at := head + Vector3(side * (big * 0.75 + ear * 0.45), big * 0.55 + ear * 0.5 - twitch * 0.3, -big * 0.25)
		pen.group(at, 0.5)
		pen.ball(at, Vector3(ear, ear * 1.05, ear * 0.62), fur)
		pen.on_surface(at, Vector3(0, ear * 0.2, ear * 0.6), Vector2(ear * 0.62, ear * 0.7), PINK)
		if lean and side > 0.0:  # a bite out of it
			pen.on_surface(at, Vector3(ear * 0.75, ear * 0.62, ear * 0.62), Vector2(1.6, 1.6), PuppetPen.INK)
	pen.group(head, 1.5)
	pen.ball(head, Vector3(big, big * 0.92, big * 0.96), fur)
	if card.has("cloth"):
		pen.ball(head + Vector3(0, big * 0.42, -big * 0.12), Vector3(big * 1.0, big * 0.62, big * 0.95), card["cloth"])
		for side: float in [-1.0, 1.0]:
			var knot := head + Vector3(side, big * 0.2, -big)
			pen.limb(knot, knot + Vector3(side * 3, 0, -4), knot + Vector3(side * 5, -7.0 + p.breath(), -5), 1.8, 2.8, card["cloth"])
	var snout: float = card["snout"]
	var root := head + Vector3(0, -big * 0.3, big * 0.45)
	var nose := head + Vector3(0, -big * 0.36, big * 0.72 + snout)
	pen.group(head + Vector3(0, 0, big * 0.8), 2.0)
	if bite > 0.05:
		pen.limb(root, root + Vector3(0, -big * 0.3 * bite, snout * 0.5), nose + Vector3(0, -big * 0.6 * bite, -snout * 0.35), big * 0.4, big * 0.24, MOUTH)
	for side: float in [-1.0, 1.0]:  # two teeth that never stopped growing
		if pen.depth_of(Vector3.BACK) > -0.2:
			var gum := nose + Vector3(side * 1.4, -big * 0.2, -snout * 0.18)
			pen.limb(gum, gum + Vector3(0, -1.5, 0.3), gum + Vector3(0, -big * 0.34 - 1.0, 0.2), 1.5, 1.2, Color("fff0c4"))
	pen.limb(root, (root + nose) / 2 + Vector3(0, 0.6, 0), nose, big * 0.56, big * 0.32, card["belly"])
	pen.on_surface(nose, Vector3(0, big * 0.12, big * 0.28), Vector2(big * 0.26, big * 0.2), card["nose"], 0.0, true)
	for side: float in [-1.0, 1.0]:  # whiskers
		var at := pen.project(nose + Vector3(side * big * 0.25, 0, -snout * 0.3))
		var out := pen.project(nose + Vector3(side * (big * 0.9 + 4.0), 0, -snout * 0.5)) - at
		if pen.depth_of(Vector3(0, 0, 1)) > -0.3:
			for i in 2:
				pen.flat_limb(at, at + out * 0.5 + Vector2(0, -1.0), at + out + Vector2(0, 3.0 * i - 2.0 + sin(now(p) * 5.0) * 0.5), 0.55, 0.3, PuppetPen.INK, false, false)
	for side: float in [-1.0, 1.0]:
		var at := Vector3(side * big * 0.48, big * 0.24, big * 0.8)
		if one_eye and side < 0.0:
			_patch(pen, head, at, big)
			continue
		var wide := big * (0.36 if one_eye else 0.29)
		p.eye(pen, head, at, Vector2(wide, wide * 1.15), card["eyes"])
		brow(pen, head, at + Vector3(0, big * 0.4, 0), side, wide * 1.1, float(card["temper"]) * (1.0 + absf(p._lunge())), 1.4)
	if one_eye and p._lunge() > 0.1:  # she spits
		var far := nose + Vector3(0, -7.0, 24.0) * p._lunge()
		pen.group(far, 10.0)
		pen.ball(far, Vector3(4.4, 3.8, 5.0), card["spit"])
		pen.ball(far + Vector3(1.5, 3.0, -8), Vector3.ONE * 2.0, card["spit"])


static func _patch(pen: PuppetPen, head: Vector3, at: Vector3, big: float) -> void:
	var leather := Color("33263f")
	pen.on_surface(head, at, Vector2(big * 0.36, big * 0.42), leather, 0.0, true)
	if seen(pen, at) > 0.12:
		var from := pen.project(head + at)
		var up := pen.project(head + Vector3(big * 0.55, big * 0.62, big * 0.62))
		var back := pen.project(head + Vector3(-big * 0.95, big * 0.1, 0))
		pen.flat_limb(from, (from + up) / 2 + Vector2(0, -1), up, 0.9, 0.9, leather, false, false)
		pen.flat_limb(from, (from + back) / 2, back, 0.9, 0.9, leather, false, false)
