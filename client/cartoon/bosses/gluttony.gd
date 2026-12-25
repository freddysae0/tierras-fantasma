extends "res://cartoon/bosses/robed.gd"
## The Bishop of Gluttony and Hunger: a table's worth of bishop with a second
## mouth in his belly. When he is "hungry" it opens and swallows the air.

const FAT := 31.0


func body(_card: Dictionary) -> Vector2:
	return Vector2(70, 82)


func face(_card: Dictionary) -> Vector3:
	return Vector3(0, 52, 58)


func draw(p: CreaturePuppet, pen: PuppetPen, card: Dictionary) -> void:
	var t := now(p)
	var push := p._lunge()
	var hungry: bool = card.get("hungry", false)
	var rocking := rock(p)
	var pulse := 1.0 + (0.0 if is_dead(p) else p.breath() * 0.02)
	var belly := Vector3(rocking.x * 1.4, FAT * 0.98 + 2.0 + rocking.y, push * 9.0)
	var radii := Vector3(FAT * 1.08 * pulse, FAT * 0.96 / pulse, FAT * 0.92)
	pen.contact(Vector2(0, 0.5), Vector2(34, 14))
	shoes(p, pen, 26.0, card["shoes"])
	pen.group(Vector3.ZERO)
	pen.ball(Vector3(belly.x * 0.4, 10, 0), Vector3(27, 5.5, 24), card["trim"], false)
	pen.ball(Vector3(belly.x * 0.4, 15, 0), Vector3(28, 6, 25), card["robe"], false)
	pen.ball(belly, radii, card["robe"])
	_mouth(p, pen, belly, hungry, push, t, card)
	var top := belly + Vector3(0, FAT * 0.82, push * 2.0)
	pen.group(top, 3.0)
	pen.ball(top, Vector3(19, 7.5, 16), card["cape"])
	pen.ball(top + Vector3(0, 4.5, 1), Vector3(13, 5, 11), Color("fffaf0"), false)
	if pen.depth_of(Vector3.BACK) > 0.1:  # the napkin
		var knot := top + Vector3(0, 3, 12)
		pen.limb(knot, knot + Vector3(0, -3, 4), knot + Vector3(0, -8, 5), 6.0, 3.4, Color("fffaf0"), false)
	var big := 11.0
	var head := top + Vector3(sin(t * 1.4) * 1.0, 13, 3 + push * 3.0)
	ribbons(pen, head, big, 18.0, card["trim"], sin(t * 1.4) * 2.0)
	pen.group(head, 8.0)
	pen.ball(head + Vector3(0, -6, 1), Vector3(13.5, 7.0, 11), card["skin"])
	pen.ball(head, Vector3(big, big * 0.95, big * 0.95), card["skin"], false)
	mitre(pen, head, big, 19.0, card["mitre"], card["trim"])
	for side: float in [-1.0, 1.0]:
		p.eye(pen, head, Vector3(side * 4.8, 1.4, 9.0), Vector2(3.3, 3.9) * (1.15 if hungry else 1.0))
		pen.on_surface(head, Vector3(side * 8.0, -4.6, 8.0), Vector2(2.8, 2.0), card["cheek"])
	brows(pen, head + Vector3(0, 0.8, 0), big, -1.3 if hungry else 0.5, 1.2)
	pen.on_surface(head, Vector3(0, -1.6, 10.6), Vector2(2.6, 2.1), card["cheek"], 0.0, true)
	line_on(pen, head, Vector3(-3.6, -6.4, 10), Vector3(0, -8.0 if not hungry else -4.6, 11), Vector3(3.6, -6.4, 10), 0.9)
	_hands(pen, belly, push, hungry, t, card)


## The mouth in the belly, with its own appetite.
func _mouth(p: CreaturePuppet, pen: PuppetPen, belly: Vector3, hungry: bool, push: float, t: float, card: Dictionary) -> void:
	var front := pen.depth_of(Vector3.BACK)
	if front < 0.15:
		return
	var open := maxf(p._bite(), 0.86 + sin(t * 6.0) * 0.08 if hungry else 0.3 + 0.05 * sin(t * 2.0))
	var from := Vector3(0, -4.0, FAT * 0.9)
	var wide := 21.0
	var tall := 4.0 + open * 13.0
	pen.on_surface(belly, from, Vector2(wide + 2.4, tall + 2.4), card["lip"], 0.0, true)
	pen.on_surface(belly, from, Vector2(wide, tall), Color("5a1430"))
	pen.on_surface(belly, from + Vector3(sin(t * 3.0) * 2.0, -tall * 0.5, 0.5), Vector2(wide * 0.55, tall * 0.42), Color("ff7f8c"))
	var narrow := minf(1.0, front * 0.5 + 0.55)
	var middle := pen.project(belly + from)
	for i in 6:
		var x := (i - 2.5) / 3.0
		var edge := tall * sqrt(maxf(0.0, 1.0 - x * x * 0.92))
		for way: float in [-1.0, 1.0]:
			if way > 0.0 and i in [0, 2, 5]:  # some are missing
				continue
			var root := middle + Vector2(x * wide * narrow, way * edge * 0.92)
			pen.flat_limb(root, root, root + Vector2(0, -way * (4.6 + open * 1.5)), 3.0 * narrow, 0.8, Color("fff8e4"), false, false)
	if hungry:  # the air that goes in
		for i in 4:
			var a := i * TAU / 4.0 + t * 2.5
			var far := Vector2(cos(a) * 42.0, sin(a) * 30.0)
			pen.flat_limb(middle + far, middle + far.rotated(0.5) * 0.8, middle + far.rotated(0.9) * 0.55, 0.5, 1.6, Color("ffe9c2"), false, false)


## A fork for a crozier, and a leg of something in the other hand.
func _hands(pen: PuppetPen, belly: Vector3, push: float, hungry: bool, t: float, card: Dictionary) -> void:
	var hand := belly + Vector3(-36, 2 - push * 7.0, 11 + push * 15.0)
	var way := Vector3(-0.1, 1.0 - maxf(push, 0.0) * 0.65, push * 0.95).normalized()
	var top := hand + way * 30.0
	var across := Vector3(1, 0, 0)
	pen.group(hand, 6.0)
	pen.limb(hand - way * (26.0 if push < 0.2 else 10.0), hand, top, 2.2, 2.2, card["trim"])
	pen.limb(top - across * 6.0 + way * 4.0, top - way * 3.0, top + across * 6.0 + way * 4.0, 2.2, 2.2, card["trim"])
	for x: float in [-6.0, 0.0, 6.0]:
		pen.limb(top + across * x + way * (3.0 if x != 0.0 else 0.0), top + across * x + way * 9.0, top + across * x + way * 17.0, 2.1, 0.9, card["trim"])
	arm(pen, belly + Vector3(-23, 15, 2), hand, Vector3(-7, 2, 0), 6.4, card["robe"], card["skin"], 1.25, 7.0)
	var other := belly + Vector3(33, 4 + (sin(t * 5.0) * 3.0 if hungry else sin(t * 1.6)) + push * 4.0, 13)
	pen.group(other, 6.0)
	var bone := other + Vector3(5, 15, 1)
	pen.limb(other, other, bone, 1.9, 1.9, BONE)
	pen.ball(bone + Vector3(1, 2, 0), Vector3(7.4, 8.4, 6.6), card["meat"])
	pen.ball(other + Vector3(-2.6, -5.6, 0), Vector3.ONE * 2.5, BONE, false)
	pen.ball(other + Vector3(0.8, -6.6, 0), Vector3.ONE * 2.5, BONE, false)
	arm(pen, belly + Vector3(23, 15, 2), other, Vector3(7, -4, 0), 6.4, card["robe"], card["skin"], 1.25, 5.0)
