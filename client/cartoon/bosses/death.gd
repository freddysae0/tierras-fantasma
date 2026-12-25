extends "res://cartoon/bosses/robed.gd"
## Death, who loses the beat: tall, kind and with two left feet. The scythe is
## more of a dancing partner than a weapon.


func body(_card: Dictionary) -> Vector2:
	return Vector2(42, 72)


func face(_card: Dictionary) -> Vector3:
	return Vector3(0, 56, 36)


func draw(p: CreaturePuppet, pen: PuppetPen, card: Dictionary) -> void:
	var t := now(p)
	var push := p._lunge()
	# It is late on every other beat.
	var beat := 0.3 if is_dead(p) else sin(t * 2.6 + 0.7 * sin(t * 1.3))
	var top := Vector3(beat * 4.0, 42, push * 7.0) + rock(p)
	var cloth: Color = card["cloth"]
	pen.contact(Vector2(0, 0.5), Vector2(22, 9))
	for side: float in [-1.0, 1.0]:
		var turn := p._cycle() + (PI if side > 0.0 else 0.0)
		var raised := maxf(0.0, cos(turn)) * 4.0 if p.moving else maxf(0.0, beat * side) * 6.0
		var foot := Vector3(side * (8.0 + raised), 3.0 + raised, 14.0 + (sin(turn) * 7.0 if p.moving else raised))
		pen.group(foot, -8.0)
		pen.limb(foot + Vector3(0, 7, -9), foot + Vector3(0, 1, -5), foot, 2.6, 2.4, BONE)
		pen.limb(foot, foot + Vector3(-2, 0, 3), foot + Vector3(-5, 0, 6), 3.8, 3.0, card["shoes"])  # both turn the same way
	robe(pen, Vector3(0, 2, 0), top, 20.0, 10.5, cloth, card["lining"])
	_list(pen, Vector3(10, 25, 12) + top * Vector3(0.4, 0, 0.4), card, t)
	var angle := -0.2 + beat * 0.1 + minf(push, 0.0) * 0.5 + maxf(push, 0.0) * 1.6
	var hand := top + Vector3(-17, -7 - push * 5.0, 10 + push * 10.0)
	_scythe(pen, hand, angle, push, card)
	arm(pen, top + Vector3(-8, -2, 1), hand, Vector3(-5, -5, 0), 4.4, cloth, BONE, 1.5, 6.0)
	# One finger up: one, two, three... sorry, again.
	var count := top + Vector3(17, 4 + beat * 3.0, 9)
	arm(pen, top + Vector3(8, -2, 1), count, Vector3(6, -8, 0), 4.4, cloth, BONE, 1.5, 4.0)
	pen.limb(count, count + Vector3(0, 3, 0), count + Vector3(1, 8, 1), 1.7, 1.4, BONE, false)
	var head := top + Vector3(-beat * 2.0, 13, 2 + push * 3.0)
	pen.group(head, 7.0)
	pen.limb(head + Vector3(0, 5, -4), head + Vector3(0, 16, -8), head + Vector3(5 + beat * 2.0, 11, -20), 10.0, 1.6, cloth)
	pen.ball(head + Vector3(0, 1, -2), Vector3(14, 14, 12), cloth)
	if cos(p._yaw) > -0.35:
		pen.on_surface(head + Vector3(0, 0, -2), Vector3(0, -1, 11.5), Vector2(11.4, 11.4), SOCKET)
		skull(p, pen, head + Vector3(0, -1.5, 5), 9.4)
		brows(pen, head + Vector3(0, -0.5, 5), 9.4, -0.9, 0.8)
		for side: float in [-1.0, 1.0]:
			pen.on_surface(head + Vector3(0, -1.5, 5), Vector3(side * 6.4, -3.6, 6.4), Vector2(1.7, 1.1), Color("f2a7a0"))
	_flower(pen, head + Vector3(10, 9, 3), card)


func _scythe(pen: PuppetPen, hand: Vector3, angle: float, push: float, card: Dictionary) -> void:
	var way := Vector3(sin(angle), cos(angle), push * 0.5)
	var over := Vector3(cos(angle), -sin(angle), 0)
	var top := hand + way * 34.0
	pen.group(hand, 5.0)
	pen.limb(hand - way * 31.0, hand + over * -2.0, top, 1.9, 1.9, card["wood"])
	pen.limb(top - over * 2.0, top + way * 13.0 + over * 14.0, top + over * 33.0 - way * 5.0, 4.6, 0.7, card["blade"])
	pen.ball(top, Vector3.ONE * 3.2, card["lining"], false)


## The list, which always hangs from the belt. Some lines are blank.
func _list(pen: PuppetPen, at: Vector3, card: Dictionary, t: float) -> void:
	pen.group(at, 3.0)
	var low := Vector3(sin(t * 2.0) * 1.5, -15, 2)
	pen.slab(at + Vector3(-4.5, 0, 0), at + Vector3(4.5, 0, 0), at + Vector3(4.5, 0, 0) + low, 0.8, card["paper"])
	pen.limb(at + Vector3(-5, 0, 0), at, at + Vector3(5, 0, 0), 2.0, 2.0, card["paper"], false)
	if pen.depth_of(Vector3(0, 0, 1)) > 0.2:
		for i in 3:
			var line := at + low * (0.35 + i * 0.22) + Vector3(0, 0, 0.5)
			pen.limb(line + Vector3(-2.6, 0, 0), line, line + Vector3(2.6 - (i % 2) * 2.0, 0, 0), 0.5, 0.5, PuppetPen.INK, false, false)


func _flower(pen: PuppetPen, at: Vector3, card: Dictionary) -> void:
	pen.group(at, 9.0)
	for i in 5:
		var a := TAU * i / 5.0
		pen.ball(at + Vector3(sin(a), cos(a), 0) * 2.9, Vector3.ONE * 2.2, card["flower"], false)
	pen.ball(at + Vector3(0, 0, 0.5), Vector3.ONE * 1.9, GOLD, false)
