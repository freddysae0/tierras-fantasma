extends "res://cartoon/bosses/robed.gd"
## The Beggar, who dances with the Emperor: small, bent and much merrier. The
## traps that he leaves on the floor stick out of his sack.


func body(_card: Dictionary) -> Vector2:
	return Vector2(40, 56)


func face(_card: Dictionary) -> Vector3:
	return Vector3(0, 38, 34)


func draw(p: CreaturePuppet, pen: PuppetPen, card: Dictionary) -> void:
	var t := now(p)
	var push := p._lunge()
	var beat := 0.4 if is_dead(p) else sin(t * 4.0)
	var hop := absf(beat) * 2.6 if not is_dead(p) else 0.0
	var hips := Vector3(beat * 2.0, 17 + hop, -2) + rock(p)
	var chest := hips + Vector3(-beat, 11, 5 + push * 5.0)
	var cloak: Color = card["cloak"]
	pen.contact(Vector2(0, 0.5), Vector2(17, 7.5))
	for side: float in [-1.0, 1.0]:
		var turn := p._cycle() + (PI if side > 0.0 else 0.0)
		var raised := maxf(0.0, cos(turn)) * 5.0 if p.moving else maxf(0.0, beat * side) * 8.0
		var foot := Vector3(side * (6.0 + raised * 0.5), 2.4 + raised, (sin(turn) * 8.0 if p.moving else raised * 0.8) + 1.0)
		var hip := hips + Vector3(side * 5, -2, 0)
		pen.group(foot, -3.0)
		if side > 0.0:  # a wooden leg
			pen.limb(hip, (hip + foot) / 2.0, foot, 3.0, 1.9, card["wood"])
		else:
			pen.limb(hip, (hip + foot) / 2.0 + Vector3(side * 2, 0, 5), foot + Vector3(0, 1, -1), 2.6, 2.2, BONE)
			pen.ball(foot + Vector3(0, -0.2, 2), Vector3(3.2, 2.2, 5.0), BONE, false)
	_sack(pen, chest + Vector3(0, 4, -15), card)
	pen.group(chest)
	for i in 7:  # the hem is in rags
		var a := TAU * (i + 0.5) / 7.0
		var out := Vector3(sin(a), 0, cos(a))
		var from := hips + out * 8.0
		pen.limb(from, from + out * 3.0 + Vector3(0, -4, 0), from + out * 4.0 + Vector3(sin(t * 4.0 + i), -9.0 - 2.0 * (i % 2), 0), 4.6, 0.7, cloak)
	pen.limb(hips, (hips + chest) / 2.0 + Vector3(0, 2, -2), chest, 11.5, 9.5, cloak)
	pen.on_surface(hips, Vector3(5, 1, 9.5), Vector2(3.4, 3.0), card["patch"], 0.3, true)
	pen.on_surface(hips, Vector3(-6, 5, 8.5), Vector2(2.6, 2.8), card["patch_2"], -0.2, true)
	pen.on_surface(hips, Vector3(-3, 1, -10), Vector2(3.4, 3.2), card["patch_2"], 0.2, true)
	var hand := chest + Vector3(-15, 2 - push * 6.0, 7 + push * 13.0)
	var way := Vector3(-0.12, 1.0 - maxf(push, 0.0) * 0.6, push).normalized()
	pen.group(hand, 5.0)
	var top := hand + way * 13.0
	pen.limb(hand - way * (25.0 if push < 0.2 else 14.0), hand + Vector3(-1.5, 0, 0), top, 1.8, 2.0, card["wood"])
	pen.limb(top + Vector3(-5, 2, 0), top + Vector3(0, -2, 0), top + Vector3(5, 2, 0), 1.9, 1.9, card["wood"])
	arm(pen, chest + Vector3(-8, 0, 0), hand, Vector3(-4, -5, 0), 3.8, cloak, BONE, 1.3, 6.0)
	# The bowl goes up and down with the music, and the coin with it.
	var bowl := chest + Vector3(16, -7 + maxf(0.0, beat) * 4.0, 9)
	arm(pen, chest + Vector3(8, 0, 0), bowl + Vector3(0, -2, 0), Vector3(5, -5, 0), 3.8, cloak, BONE, 1.3, 3.0)
	pen.group(bowl, 6.0)
	pen.ball(bowl, Vector3(6.4, 4.0, 6.4), card["wood"])
	pen.ellipse(pen.project(bowl + Vector3(0, 2.4, 0)), Vector2(5.0, 1.9), SOCKET)
	if not is_dead(p):
		pen.ball(bowl + Vector3(0, 6.0 + maxf(0.0, -beat) * 7.0, 0), Vector3(2.4, 2.4, 1.2), GOLD, false)
	var head := chest + Vector3(-beat * 1.5, 10.5, 7 + push * 3.0)
	pen.group(head, 7.0)
	skull(p, pen, head, 9.6, card["bone"], maxf(p._bite(), 0.55))
	var hat := head + Vector3(0, 6.5, -1.5)
	pen.ball(hat, Vector3(15.5, 2.4, 13.5), card["hat"])
	pen.limb(hat + Vector3(0, 2, 0), hat + Vector3(1, 7, -1), hat + Vector3(6, 7, -3), 8.4, 5.0, card["hat"])
	pen.ball(hat + Vector3(0, 2.2, 0), Vector3(8.8, 1.8, 8.4), card["patch"], false)


## A sack on his back with a trap that does not fit in it.
func _sack(pen: PuppetPen, at: Vector3, card: Dictionary) -> void:
	pen.group(at, -1.0)
	for i in 5:
		var a := (i - 2) * 0.5
		var root := at + Vector3(sin(a) * 9.0, 9.0 + cos(a) * 3.0, -1)
		pen.limb(root, root, root + Vector3(sin(a) * 5.0, 6.0, 0), 2.2, 0.5, card["iron"])
	pen.limb(at + Vector3(-9, 8, -1), at + Vector3(0, 17, -1), at + Vector3(9, 8, -1), 2.2, 2.2, card["iron"])
	pen.ball(at, Vector3(12, 12, 9), card["sack"])
	pen.on_surface(at, Vector3(4, -3, -8.5), Vector2(3.6, 3.4), card["patch"], 0.3, true)
