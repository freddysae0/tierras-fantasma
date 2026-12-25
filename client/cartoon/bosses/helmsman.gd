extends "res://cartoon/bosses/boss_parts.gd"
## The pilot who never let go: a ghost and his ship's wheel, that turns by itself
## and spins when he strikes. He does not move from it.

const HUB := Vector3(0, 25, 17)
const RIM := 15.5


func body(_card: Dictionary) -> Vector2:
	return Vector2(48, 80)


func face(_card: Dictionary) -> Vector3:
	return Vector3(0, 63, 40)


func draw(p: CreaturePuppet, pen: PuppetPen, card: Dictionary) -> void:
	var t := now(p)
	var push := p._lunge()
	var coat: Color = card["coat"]
	var pale: Color = card["color"]
	var drift := sin(t * 1.8) * 1.6
	var steer := sin(t * 0.9) * 0.55
	if p.action.kind == UnitAction.Kind.ATTACK:
		steer += push * 1.5
	var tip := sin(steer) * 4.0
	var chest := Vector3(tip * 0.6, 43.0 + drift, push * 3.0 - 2.0)
	pen.contact(Vector2(0, 2), Vector2(24, 11), 0.3)
	# He has no legs: he is a rag of mist tied to the post.
	if not is_dead(p):
		pen.glow(pen.project(chest), Vector2(44, 52), Color(pale, 0.16))
	pen.group(Vector3(0, 0, -3))
	for i in 5:
		var a := (i - 2.0) / 2.0
		var sway := sin(t * 2.6 + i * 1.3) * 3.0
		var root := chest + Vector3(a * 10.0, -14, 0)
		pen.limb(root, root + Vector3(sway * 0.4, -10, -3), Vector3(a * 19.0 + sway, 9.0 - (i % 2) * 6.0 + absf(a) * 5.0, -6), 6.6, 0.9, pale)
	pen.limb(chest + Vector3(0, 3, 0), chest + Vector3(0, -8, 0), chest + Vector3(0, -10, 0), 11.5, 13.5, coat)
	pen.ball(chest, Vector3(14.0, 13.0, 11.5), coat)
	for i in 3:
		pen.on_surface(chest, Vector3(0, 5.0 - i * 6.5, 11.4), Vector2(1.5, 1.5), card["gold"], 0.0, true)
	_wheel(pen, card, steer)
	for side: float in [-1.0, 1.0]:
		var from := chest + Vector3(side * 12.0, 5, 1)
		var a := PI / 2.0 - side * 1.05 + steer * 0.35
		var hand := HUB + Vector3(cos(a) * RIM, sin(a) * RIM, 1.5)
		pen.group(hand, 5.0)
		pen.ball(hand, Vector3(4.6, 4.2, 4.6), pale)
		arm_group(pen, from, 6.0)
		pen.limb(from, from + Vector3(side * 13, -7, 4), hand + Vector3(side * 1.0, 1.5, -2.0), 6.0, 4.0, coat)
	_head(p, pen, card, chest + Vector3(tip * 0.5, 20.0 + p.breath() * 0.5, 2.5 + push * 3.0), push)


func _wheel(pen: PuppetPen, card: Dictionary, steer: float) -> void:
	var wood: Color = card["wood"]
	pen.group(HUB, -6.0)
	pen.limb(Vector3(0, 3, HUB.z - 3), Vector3(0, 12, HUB.z - 3), HUB + Vector3(0, 0, -3), 5.0, 3.4, wood.darkened(0.25))
	pen.ball(Vector3(0, 2.6, HUB.z - 3), Vector3(9, 2.8, 6), wood.darkened(0.25))
	pen.group(HUB, 0.0)
	for i in 8:
		var a := steer + TAU * i / 8.0
		var out := Vector3(cos(a), sin(a), 0)
		pen.limb(HUB, HUB + out * 10.0, HUB + out * (RIM + 5.5), 1.5, 2.0, wood.lightened(0.12))
	for i in 8:
		var a := steer + TAU * i / 8.0
		var half := PI / 8.0
		var from := HUB + Vector3(cos(a - half), sin(a - half), 0) * RIM
		var to := HUB + Vector3(cos(a + half), sin(a + half), 0) * RIM
		pen.limb(from, HUB + Vector3(cos(a), sin(a), 0) * RIM * 1.085, to, 2.5, 2.5, wood, false)
	pen.group(HUB, 1.0)
	pen.ball(HUB, Vector3(4.2, 4.2, 3.0), card["gold"])


func _head(p: CreaturePuppet, pen: PuppetPen, card: Dictionary, head: Vector3, push: float) -> void:
	var pale: Color = card["color"]
	var hair: Color = card["hair"]
	pen.group(head + Vector3(0, 0, 3), 1.0)
	pen.ball(head, Vector3(11.5, 11.5, 10.5), pale)
	pen.ball(head + Vector3(0, -1.0, -3.5), Vector3(12.2, 10.5, 9.0) if pen.depth_of(Vector3.BACK) < 0.3 else Vector3.ONE, hair)
	for side: float in [-1.0, 1.0]:  # sockets, and two lights that look at the horizon
		var at := Vector3(side * 4.8, 3.6, 9.6)
		pen.on_surface(head, at, Vector2(5.0, 5.4), card["socket"])
		p.eye(pen, head, at, Vector2(3.9, 4.4), card["eyes"])
	if pen.depth_of(Vector3.BACK) > -0.35:
		var chin := head + Vector3(0, -6.0, 7.2)
		var blown := sin(now(p) * 2.0) * 2.0
		for i in 3:
			var a := i - 1.0
			pen.limb(chin + Vector3(a * 5.0, 0, -absf(a) * 2.0), chin + Vector3(a * 6.0, -7, 2), chin + Vector3(a * 4.0 + blown, -13.0 + absf(a) * 4.0, 1), 4.4, 0.9, hair)
		pen.ball(chin + Vector3(0, 1, 0), Vector3(7.6, 3.2, 3.6), hair, false, false)
		mouth(pen, head, Vector3(0, -4.4, 10.6), 2.8, -1.0, 0.25 + p._bite() * 0.9)
	for side: float in [-1.0, 1.0]:
		brow(pen, head, Vector3(side * 4.8, 9.6, 9.2), side, 3.6, 0.4 + absf(push) * 1.6, 1.7, hair)
	# The hat of the open sea: a brim that the wind has turned up.
	var top := head + Vector3(0, 12.0, -1.5)
	pen.group(top, 8.0)
	pen.ball(top, Vector3(18.0, 2.4, 11.5), card["hat"])
	pen.ball(top + Vector3(0, 5.0, -0.5), Vector3(10.6, 7.6, 8.6), card["hat"])
	pen.limb(top + Vector3(8, 6, 0), top + Vector3(14, 16, -4), top + Vector3(21.0 + sin(now(p) * 2.4) * 2.0, 10, -8), 2.6, 0.8, card["feather"])
