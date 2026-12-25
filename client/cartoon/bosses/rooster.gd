extends "res://cartoon/bosses/robed.gd"
## The Bronze Rooster: plates, rivets, a tail like a fan of sickles and a key in
## its back that never stops turning.


func body(_card: Dictionary) -> Vector2:
	return Vector2(52, 78)


func face(_card: Dictionary) -> Vector3:
	return Vector3(0, 65, 44)


func fall_turn() -> float:
	return PI * 0.44


func draw(p: CreaturePuppet, pen: PuppetPen, card: Dictionary) -> void:
	var t := now(p)
	var push := p._lunge()
	var metal: Color = card["metal"]
	# A machine: it moves in jerks, tick, tock.
	var tick := 0.0 if is_dead(p) else signf(sin(t * 3.4)) * minf(1.0, absf(sin(t * 3.4)) * 5.0)
	var rocking := rock(p)
	var center := Vector3(rocking.x, 29 + rocking.y, push * 7.0)
	pen.contact(Vector2(0, 0.5), Vector2(21, 9))
	for side: float in [-1.0, 1.0]:
		var turn := p._cycle() + (PI if side > 0.0 else 0.0)
		var foot := Vector3(side * 7.5, 2.0 + (maxf(0.0, cos(turn)) * 6.0 if p.moving else 0.0), 1.0 + (sin(turn) * 9.0 if p.moving else 0.0))
		var hip := center + Vector3(side * 7.0, -8, -1)
		pen.group(foot + Vector3(0, 0, 2), -14.0)
		pen.limb(hip, (hip + foot) / 2.0 + Vector3(0, 0, -4), foot, 3.6, 1.9, card["copper"])
		for i in 3:
			var toe := foot + Vector3((i - 1) * 4.6, -0.5, 7.0 - absf(i - 1.0) * 1.5)
			pen.limb(foot, (foot + toe) / 2.0 + Vector3(0, 1.4, 0), toe, 2.0, 1.0, card["copper"], false)
		pen.limb(foot + Vector3(0, 5, -1), foot + Vector3(0, 5, -4), foot + Vector3(0, 7, -7), 1.5, 0.5, GOLD, false)
	_tail(p, pen, center, card, tick)
	# The key in its back.
	var spin := t * 1.6
	var stem := center + Vector3(0, 11, -8)
	pen.group(stem, -1.0)
	var top := stem + Vector3(0, 12, -5)
	pen.limb(stem, stem, top, 1.8, 1.8, card["iron"])
	for side: float in [-1.0, 1.0]:
		var lobe := top + Vector3(cos(spin) * 4.6 * side, 2.5, sin(spin) * 4.6 * side)
		pen.ball(lobe, Vector3.ONE * 4.2, card["iron"], false)
	pen.group(center)
	pen.ball(center, Vector3(14, 13, 16), metal)
	var chest := center + Vector3(0, 7, 8)
	pen.ball(chest, Vector3(11.5, 12, 10.5), metal, false)
	if pen.depth_of(Vector3(0, 0, 1)) > 0.25:  # a little window with its works
		var hole := Vector3(0, -3, 11)
		pen.on_surface(chest, hole, Vector2(7.4, 7.4), GOLD, 0.0, true)
		pen.on_surface(chest, hole, Vector2(5.6, 5.6), SOCKET)
		var gear := chest + hole
		for i in 3:
			var a := spin * 0.7 + i * PI / 3.0
			var tooth := Vector3(sin(a), cos(a), 0) * 4.6
			pen.limb(gear - tooth, gear, gear + tooth, 1.1, 1.1, card["copper"], false, false)
		pen.on_surface(chest, hole, Vector2(2.8, 2.8), card["copper"])
	for i in 4:
		var a := 0.9 + i * 1.45
		pen.on_surface(center, Vector3(sin(a) * 13.0, 5, cos(a) * 14.0), Vector2(1.1, 1.1), card["dark"])
	_wings(pen, center, push, card)
	var head := chest + Vector3(tick * 1.2, 25 - minf(push, 0.0) * 5.0 - maxf(push, 0.0) * 19.0, 4 + push * 16.0)
	pen.group((chest + head) / 2.0, 2.0)
	for i in 4:  # rings of the neck
		var at := (chest + Vector3(0, 6, 0)).lerp(head, i / 4.0)
		pen.ball(at, Vector3(9.4 - i * 0.9, 5.4, 9.0 - i * 0.9), metal if i % 2 == 0 else GOLD, i % 2 == 0)
	_head(p, pen, head, card)


func _tail(p: CreaturePuppet, pen: PuppetPen, center: Vector3, card: Dictionary, tick: float) -> void:
	var root := center + Vector3(0, 5, -12)
	var colors := [card["copper"], card["patina"], card["metal"], card["patina_2"], card["copper"], card["patina"], card["metal"]]
	for i in 7:
		var a := (i - 3) / 3.0
		pen.group(root + Vector3(0, 0, -3.0 + absf(a) * 2.0), -3.0)
		var out := Vector3(a * 12.0, 30.0 - absf(a) * 7.0, -9.0)
		var tip := Vector3(a * 29.0 + tick * 0.8, 31.0 - a * a * 19.0, -21.0 - p.effort() * 5.0)
		pen.limb(root, root + out * 1.25, root + tip, 5.4, 2.0, colors[i])


func _wings(pen: PuppetPen, center: Vector3, push: float, card: Dictionary) -> void:
	var open := absf(push)
	for side: float in [-1.0, 1.0]:
		var root := center + Vector3(side * 12.5, 5, 3)
		pen.group(root, 3.0 if pen.depth_of(Vector3(side, 0, 0)) > -0.35 else -9.0)
		for i in 3:
			var tip := root + Vector3(side * (3.0 + open * (15.0 - i * 3.0)), -4.0 - i * 3.4 + open * (12.0 - i * 5.0), -17.0 + i * 5.0 + open * 6.0)
			pen.limb(root, (root + tip) / 2.0 + Vector3(side * 3.0, 2, 0), tip, 5.6, 2.4, [card["patina"], card["patina_2"], card["patina"]][i])
		pen.ball(root, Vector3(4.0, 6.4, 6.4), card["copper"], false)
		pen.on_surface(root, Vector3(side * 4.0, 0, 0), Vector2(1.7, 1.7), GOLD)


func _head(p: CreaturePuppet, pen: PuppetPen, head: Vector3, card: Dictionary) -> void:
	var big := 9.4
	var bite := p._bite()
	pen.group(head, 5.0)
	for i in 4:  # the comb
		var z := 6.0 - i * 4.4
		var from := head + Vector3(0, 6.0, z)
		pen.limb(from, from + Vector3(0, 4, 0), from + Vector3(0, [6.0, 9.5, 9.0, 5.5][i], -1.5 - i), 3.6, 2.2, card["comb"], false)
	for side: float in [-1.0, 1.0]:  # wattles
		var from := head + Vector3(side * 2.4, -7, 7)
		pen.limb(from, from, from + Vector3(side * 0.6, -6.0 - bite * 2.0, 0), 1.8, 3.0, card["comb"], false)
	pen.ball(head, Vector3(big, big * 0.95, big), card["metal"])
	if cos(p._yaw) > -0.5:
		var root := head + Vector3(0, -1.0, 7.0)
		pen.limb(root + Vector3(0, -1.5 - bite * 2.0, 0), root + Vector3(0, -2.5 - bite * 4.0, 5), root + Vector3(0, -3.0 - bite * 8.0, 9), 3.0, 0.9, Color(GOLD).darkened(0.18))
		pen.limb(root, root + Vector3(0, 2, 7), root + Vector3(0, -2.6 + bite * 3.0, 14), 4.4, 0.9, GOLD)
	for side: float in [-1.0, 1.0]:
		var at := Vector3(side * big * 0.56, big * 0.24, big * 0.68)
		pen.on_surface(head, at, Vector2(4.6, 4.8), card["copper"], 0.0, true)
		p.eye(pen, head, at * 1.03, Vector2(3.3, 3.6))
		line_on(pen, head, Vector3(side * 1.6, 5.2, 8.0), Vector3(side * 4.4, 7.0, 7.4), Vector3(side * 8.0, 7.6, 5.4), 1.0)
