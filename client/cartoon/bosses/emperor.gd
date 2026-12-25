extends "res://cartoon/bosses/robed.gd"
## The Emperor of the Danse Macabre: bones, crown and cape, and a very slow,
## very proud step.

const SPOTS := [Vector3(-9, -1, 7), Vector3(-3.5, -2.5, 10), Vector3(4, -2, 10), Vector3(9.5, 0, 6), Vector3(-7, 0, -8), Vector3(5, -1, -9)]


func body(_card: Dictionary) -> Vector2:
	return Vector2(42, 74)


func face(_card: Dictionary) -> Vector3:
	return Vector3(0, 58, 36)


func draw(p: CreaturePuppet, pen: PuppetPen, card: Dictionary) -> void:
	var t := now(p)
	var push := p._lunge()
	var rocking := rock(p)
	var beat := 0.35 if is_dead(p) else sin(t * 2.0)
	var hips := Vector3(beat * 2.4, 23, 0) + rocking
	var chest := hips + Vector3(-beat * 1.4, 14, push * 6.0)
	pen.contact(Vector2(0, 0.5), Vector2(21, 9))
	_cape(p, pen, chest, beat, card)
	for side: float in [-1.0, 1.0]:
		var turn := p._cycle() + (PI if side > 0.0 else 0.0)
		var raised := maxf(0.0, cos(turn)) * 5.0 if p.moving else maxf(0.0, beat * side) * 8.0
		var foot := Vector3(side * (7.0 + raised * 0.4), 3.0 + raised, (sin(turn) * 9.0 if p.moving else raised * 0.9) + 2.0)
		var hip := hips + Vector3(side * 5, 0, 0)
		pen.group(foot, -4.0)
		pen.limb(hip, (hip + foot) / 2.0 + Vector3(side * 3, 0, 5 + raised), foot + Vector3(0, 2, -2), 3.4, 2.6, BONE)
		pen.limb(foot + Vector3(0, 0, -3), foot + Vector3(0, -1, 3), foot + Vector3(side * 1.5, 1.5, 9), 3.6, 1.2, card["shoes"])
	pen.group(chest)
	pen.ball(hips + Vector3(0, 0, 0), Vector3(12.5, 5.5, 10), card["tunic"])
	pen.limb(hips, (hips + chest) / 2.0, chest, 8.5, 10.5, card["tunic"])
	pen.on_surface((hips + chest) / 2.0, Vector3(0, 1.5, 9), Vector2(5.4, 6.4), SOCKET)
	for y: float in [-2.5, 1.0, 4.5]:
		line_on(pen, (hips + chest) / 2.0, Vector3(-4.4, y + 0.6, 8), Vector3(0, y - 1.2, 9), Vector3(4.4, y + 0.6, 8), 0.95, BONE)
	pen.on_surface(hips, Vector3(0, 3.0, 9), Vector2(3.4, 2.4), GOLD, 0.0, true)
	# The sceptre comes down on whoever is there; the other hand never leaves the hip.
	var high := Vector3(-19, 13 - push * 13.0, 5 + push * 12.0)
	var hand := chest + high + Vector3(0, beat * 1.5, 0)
	var way := Vector3(-0.35 + maxf(push, 0.0) * 0.5, 1.0 - maxf(push, 0.0) * 1.5, push * 0.7).normalized()
	pen.group(hand, 5.0)
	pen.limb(hand - way * 9.0, hand, hand + way * 17.0, 1.7, 1.7, GOLD)
	pen.ball(hand + way * 20.0, Vector3.ONE * 4.6, card["gem"])
	pen.ball(hand + way * 25.0, Vector3.ONE * 2.0, GOLD, false)
	arm(pen, chest + Vector3(-9, 2, 0), hand, Vector3(-5, -7, 0), 4.6, card["tunic"], BONE, 0.8, 6.0)
	arm(pen, chest + Vector3(9, 2, 0), hips + Vector3(11, 3, 5), Vector3(13, 0, -2), 4.6, card["tunic"], BONE, 0.8, 3.0)
	var neck := chest + Vector3(0, 7, 0)
	pen.group(neck, 4.0)
	pen.ball(neck, Vector3(13.5, 4.6, 11), Color("fff8ea"))
	for spot: Vector3 in SPOTS:
		pen.on_surface(neck, spot, Vector2(0.9, 1.5), PuppetPen.INK)
	var head := neck + Vector3(-beat * 1.8, 13.5, 1.5 + push * 3.0)
	pen.group(head, 7.0)
	skull(p, pen, head, 11.0, BONE, p._bite())
	brows(pen, head, 11.0, 0.7, 1.0)
	_crown(pen, head + Vector3(0, 8.5, -0.5), card)


func _cape(p: CreaturePuppet, pen: PuppetPen, chest: Vector3, beat: float, card: Dictionary) -> void:
	var fly := p.effort() * 9.0
	var low := Vector3(-beat * 4.0, 20.0 + fly * 0.4, -13.0 - fly)
	pen.group(Vector3(0, 0, -9), -4.0)
	pen.ball(low + Vector3(0, -9, 0), Vector3(24.5, 7, 7), Color("fff8ea"), false)
	pen.ball(low + Vector3(0, -5.5, 0), Vector3(24, 7, 7), card["cape"], false)
	pen.limb(low, low + Vector3(0, 10, -2), chest + Vector3(0, 2, -5), 20.0, 11.0, card["cape"])


func _crown(pen: PuppetPen, at: Vector3, card: Dictionary) -> void:
	for i in 6:
		var a := TAU * (i + 0.5) / 6.0
		var out := Vector3(sin(a), 0, cos(a))
		pen.limb(at + out * 7.5, at + out * 9.0 + Vector3(0, 4, 0), at + out * 10.5 + Vector3(0, 9, 0), 3.0, 0.9, GOLD)
		pen.ball(at + out * 10.7 + Vector3(0, 10, 0), Vector3.ONE * 1.7, GOLD, false)
	pen.ball(at, Vector3(9.6, 3.2, 9.2), GOLD)
	for a: float in [-1.0, 0.0, 1.0, PI]:
		pen.on_surface(at, Vector3(sin(a) * 9.0, 0.4, cos(a) * 9.0), Vector2(1.8, 1.8), card["gem"], 0.0, true)
