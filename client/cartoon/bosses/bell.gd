extends "res://cartoon/bosses/robed.gd"
## The Twelve Strokes: a bell that is alive. It hangs from its own yoke, whose
## ropes are its arms, and hops on its clapper. It is as round from every side,
## so its swing is worked out on the screen.

const LONG := 34.0  # from the yoke to its mouth


func body(_card: Dictionary) -> Vector2:
	return Vector2(66, 76)


func face(_card: Dictionary) -> Vector3:
	return Vector3(0, 40, 54)


func draw(p: CreaturePuppet, pen: PuppetPen, card: Dictionary) -> void:
	var t := now(p)
	var push := p._lunge()
	var metal: Color = card["metal"]
	var hop := absf(sin(p._cycle())) * 6.0 if p.moving else 0.0
	var swing := 0.0 if is_dead(p) else (sin(p._cycle()) * 0.16 if p.moving else sin(t * 1.7) * 0.06)
	# Forward it swings with the blow; to the sides, with the tick of the clock.
	var down := Vector3(sin(swing), -cos(swing), push * 0.55).normalized()
	var pivot := Vector3(0, 56 + hop + absf(push) * 3.0, -push * 4.0)
	var rim := pivot + down * LONG
	pen.contact(Vector2(0, 0.5), Vector2(27, 11), 0.36)
	# The clapper is late.
	var late := pivot + (down + Vector3(sin(t * 1.7 - 0.9) * 0.08, 0, -push * 0.25)).normalized() * (LONG + 15.0)
	late.y = maxf(late.y, 7.0)
	pen.group(Vector3.ZERO, 14.0)
	pen.limb(rim + Vector3(0, 2, 0), (rim + late) / 2.0, late, 2.4, 2.8, card["iron"])
	pen.ball(late, Vector3.ONE * 7.0, card["iron"])
	pen.group(Vector3.ZERO)
	var axis := pen.project(rim) - pen.project(pivot)
	var turn := axis.angle() - PI / 2.0
	pen.ellipse(pen.project(rim), Vector2(31, 11.5), metal, turn, false, true)
	for i in 3:  # it opens like a skirt
		pen.ellipse(pen.project(rim - down * (3.0 + i * 3.4)), Vector2(28.6 - i * 2.2, 11.5), metal, turn, false, true)
	pen.limb(rim - down * 14.0, rim - down * 18.0, pivot + down * 6.0, 22.5, 14.5, metal)
	var over := pen.project(rim) + axis.normalized() * 2.6
	pen.ellipse(over, Vector2(26, 8.2), PuppetPen.INK, turn)
	pen.ellipse(over + axis.normalized() * 0.8, Vector2(24.6, 6.8), Color("6b2440"), turn)
	_marks(pen, rim - down * 7.0, card)
	var middle := rim - down * 20.0
	for side: float in [-1.0, 1.0]:
		pen.on_surface(middle, Vector3(side * 8.0, 0.5, 18), Vector2(6.6, 7.4), card["dark"])
		p.eye(pen, middle, Vector3(side * 8.0, 0.5, 18.4), Vector2(5.4, 6.2))
		line_on(pen, middle, Vector3(side * 3.5, 8.4, 17), Vector3(side * 8.0, 10.6, 16.4), Vector3(side * 13.0, 11.0, 14), 1.3)
	_yoke(pen, pivot, down, push, t, card)


## Twelve strokes, twelve marks round it.
func _marks(pen: PuppetPen, at: Vector3, card: Dictionary) -> void:
	for i in 12:
		var a := TAU * (i + 0.5) / 12.0
		pen.on_surface(at, Vector3(sin(a) * 25.0, 0, cos(a) * 25.0), Vector2(1.7, 2.9), card["mark"], 0.0, false)


func _yoke(pen: PuppetPen, pivot: Vector3, down: Vector3, push: float, t: float, card: Dictionary) -> void:
	var top := pivot + Vector3(0, 5, 0)
	pen.group(Vector3.ZERO, 3.0)
	pen.limb(pivot + down * 5.0, pivot, top, 6.0, 5.0, card["iron"])
	pen.group(Vector3.ZERO, 6.0)
	for side: float in [-1.0, 1.0]:
		pen.limb(top, top + Vector3(side * 17, 0, 0), top + Vector3(side * 31, 8, 0), 6.4, 4.2, card["wood"], false)
	pen.ball(top, Vector3(5.0, 7.4, 6.6), card["iron"], false)
	pen.on_surface(top, Vector3(0, 0, 6.6), Vector2(1.8, 1.8), GOLD)
	pen.on_surface(top, Vector3(0, 0, -6.6), Vector2(1.8, 1.8), GOLD)
	for side: float in [-1.0, 1.0]:
		var from := top + Vector3(side * 30, 7, 0)
		var hand := from + Vector3(side * 3.0 + sin(t * 1.7 + side) * 2.0, -33 + maxf(push, 0.0) * 4.0 - minf(push, 0.0) * 22.0, 3 + push * 18.0)
		pen.group((from + hand) / 2.0, 9.0 if pen.depth_of(Vector3(side, 0, 0)) > -0.4 else -9.0)
		pen.ball(from, Vector3.ONE * 5.0, card["iron"], false)
		pen.limb(from, (from + hand) / 2.0 + Vector3(side * 5, 0, 0), hand, 1.8, 1.8, card["rope"])
		pen.ball(hand, Vector3.ONE * 4.4, card["rope"])  # a knot, and the frayed end
		for i in 3:
			pen.limb(hand, hand + Vector3((i - 1) * 2.0, -4, 0), hand + Vector3((i - 1) * 3.6, -9, 0), 1.8, 0.9, card["rope"], false)
