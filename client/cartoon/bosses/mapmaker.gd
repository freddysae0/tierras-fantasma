extends "res://cartoon/bosses/robed.gd"
## Violante, with the map of everything in her hands, and the Blank behind her,
## which speaks with her voice. "alone": it has let go of her, and only it fights;
## the hole in its chest has her shape.

const WHITE := Color("ffffff")
const EDGE := Color("d5d8f0")


func body(card: Dictionary) -> Vector2:
	return Vector2(52, 88) if card.get("alone", false) else Vector2(56, 92)


func face(card: Dictionary) -> Vector3:
	return Vector3(0, 72, 46) if card.get("alone", false) else Vector3(0, 46, 40)


func draw(p: CreaturePuppet, pen: PuppetPen, card: Dictionary) -> void:
	var t := now(p)
	if card.get("alone", false):
		_blank_alone(p, pen, t, p._lunge(), card)
	else:
		pen.contact(Vector2(0, 0.5), Vector2(27, 13))
		_blank_behind(p, pen, t, p._lunge())
		_violante(p, pen, t, p._lunge(), card)


## A block with its edges along three directions: only the faces we see.
static func block(pen: PuppetPen, at: Vector3, x: Vector3, y: Vector3, z: Vector3, front := WHITE, side := EDGE) -> void:
	for face_of: Array in [[y, x, z, WHITE], [x, y, z, side], [z, x, y, front]]:
		for way: float in [-1.0, 1.0]:
			var out: Vector3 = face_of[0] * way
			var toward := pen.depth_of(out.normalized()) + out.normalized().y * 0.5
			if toward < 0.12:
				continue
			var u: Vector3 = face_of[1]
			var v: Vector3 = face_of[2]
			pen.slab(at + out - u + v, at + out + u + v, at + out + u - v, 0.25, face_of[3])


## Two straight eyes and a straight mouth on the front of a block.
static func blank_face(p: CreaturePuppet, pen: PuppetPen, at: Vector3, x: Vector3, y: Vector3, open: float) -> void:
	if pen.depth_of(Vector3.BACK) < 0.2:
		return
	for side: float in [-1.0, 1.0]:
		var eye_at := at + x * side * 0.46 + y * 0.16
		var u := x * 0.2
		var v := y * (0.3 if not p.blinking() or is_dead(p) else 0.03)
		if is_dead(p):
			pen.limb(eye_at - u + v, eye_at, eye_at + u - v, 0.9, 0.9, PuppetPen.INK, false, false)
			pen.limb(eye_at - u - v, eye_at, eye_at + u + v, 0.9, 0.9, PuppetPen.INK, false, false)
			continue
		pen.slab(eye_at - u + v, eye_at + u + v, eye_at + u - v, 0.2, PuppetPen.INK, false)
		if not p.blinking():
			var shine := eye_at + v * 0.45 - u * 0.3
			pen.slab(shine - u * 0.35 + v * 0.3, shine + u * 0.35 + v * 0.3, shine + u * 0.35 - v * 0.3, 0.1, WHITE, false)
	var mouth := at - y * 0.52
	var wide := x * 0.34
	var tall := y * (0.05 + open * 0.24)
	pen.slab(mouth - wide + tall, mouth + wide + tall, mouth + wide - tall, 0.1, PuppetPen.INK, false)


## Squares of nothing that go round it.
static func squares(p: CreaturePuppet, pen: PuppetPen, t: float, high: float, far: float, count: int) -> void:
	for i in count:
		var a := t * 0.5 + TAU * i / count
		var at := Vector3(sin(a) * far, high * (0.25 + 0.75 * fmod(i * 0.618, 1.0)) + sin(t * 1.3 + i * 2.0) * 3.0, cos(a) * far * 0.6)
		var half := 2.6 + (i % 3) * 1.1
		pen.group(at, 1.0)
		block(pen, at, Vector3(half, 0, 0), Vector3(0, half, 0), Vector3(0, 0, 1.2))


func _blank_behind(p: CreaturePuppet, pen: PuppetPen, t: float, push: float) -> void:
	var lean := sin(t * 0.9) * 0.025
	var x := Vector3(cos(lean), sin(lean), 0)
	var y := Vector3(-sin(lean), cos(lean), 0)
	var back := Vector3(0, 0, -16.0 + push * 4.0)
	pen.group(back, -2.0)
	block(pen, back + y * 33.0, x * 21.0, y * 32.0, Vector3(0, 0, 5))
	pen.group(back + Vector3(0, 0, 1), -1.0)
	var head := back + y * 78.0 + Vector3(sin(t * 0.9) * 1.5, rock(p).y, 3)
	block(pen, head, x * 15.0, y * 11.5, Vector3(0, 0, 6))
	blank_face(p, pen, head + Vector3(0, 0, 6.2), x * 15.0, y * 11.5, maxf(p._bite(), 0.25 + 0.25 * sin(t * 4.0)))
	squares(p, pen, t, 80.0, 34.0, 4)


func _blank_alone(p: CreaturePuppet, pen: PuppetPen, t: float, push: float, card: Dictionary) -> void:
	var rocking := rock(p)
	var lean := 0.0 if is_dead(p) else sin(t * 0.9) * 0.04 + rocking.x * 0.02
	var x := Vector3(cos(lean), sin(lean), 0)
	var y := Vector3(-sin(lean), cos(lean), 0)
	var z := Vector3(0, 0, 1)
	pen.contact(Vector2(0, 0.5), Vector2(26, 11))
	# Sheets with nothing on them, one before the other. They do not reach the floor.
	var chest := Vector3(0, 37 + rocking.y, push * 6.0)
	pen.group(chest * Vector3(1, 1, 0.3), -6.0)
	block(pen, chest + x * 6.0 - y * 7.0 - z * 6.0, x * 17.0, y * 23.0, z * 1.6)
	pen.group(chest * Vector3(1, 1, 0.3))
	block(pen, chest, x * 20.0, y * 24.0, z * 2.4)
	if pen.depth_of(Vector3.BACK) > 0.2:  # the place where she was
		var hole := chest + Vector3(0, 0, 2.6)
		var gone: Color = card["void"]
		pen.ball(hole + y * 11.0, Vector3(7.4, 7.2, 0.2), gone, false, false)
		pen.limb(hole + y * 2.0, hole - y * 5.0, hole - y * 11.0, 4.6, 9.4, gone, false, false)
		pen.limb(hole + y * 9.0 + x * 6.0, hole + x * 11.0 + y * 4.0, hole + x * 9.0 - y * 5.0, 2.6, 1.4, gone, false, false)
	var head := chest + y * 37.0 + Vector3(sin(t * 0.9) * 2.0 - 3.0, 0, 4.0 + push * 6.0)
	pen.group(head, 4.0)
	block(pen, head, x * 17.0 - y * 1.4, y * 12.5 + x * 1.0, z * 2.4)
	blank_face(p, pen, head + z * 2.6, x * 17.0 - y * 1.4, y * 12.5 + x * 1.0, maxf(p._bite(), 0.2))
	# Arms like rulers. The blow is an edge that comes forward.
	for side: float in [-1.0, 1.0]:
		var from := chest + x * side * 25.0 + y * 17.0
		var way := Vector3(side * (0.28 - maxf(push, 0.0) * 0.4), -1.0 - minf(push, 0.0) * 1.9 + maxf(push, 0.0) * 0.55, 0.15 + push * 0.9).normalized()
		var over := Vector3(way.y, -way.x, 0).normalized() if absf(way.z) < 0.9 else Vector3.RIGHT
		var middle := from + way * 19.0
		pen.group(middle, 5.0 if pen.depth_of(Vector3(side, 0, 0)) > -0.5 else -10.0)
		block(pen, middle, over * 4.4, way * 21.0, way.cross(over).normalized() * 1.6)
	squares(p, pen, t, 84.0, 36.0, 6)


func _violante(p: CreaturePuppet, pen: PuppetPen, t: float, push: float, card: Dictionary) -> void:
	var top := Vector3(0, 28, 7.0 + push * 5.0) + rock(p) * Vector3(0.8, 1, 1)
	robe(pen, Vector3(0, 1, 6), top, 14.5, 7.4, card["dress"], card["trim"])
	pen.group(top, 1.5)
	pen.ball(top + Vector3(0, -1.0, 0), Vector3(8.6, 4.4, 7.4), card["trim"])
	var big := 10.5
	var head := top + Vector3(0, 12.0, 1.5 + push * 2.0)
	var hair: Color = card["hair"]
	pen.group(head + Vector3(0, 0, -4), 3.0)
	pen.ball(head + Vector3(0, 1.4, -2.4), Vector3(big * 1.1, big * 1.06, big * 0.96), hair)
	# The braid goes over one shoulder, and ends as if dipped in ink.
	var knot := head + Vector3(8.5, -6, -1)
	pen.group(knot, 8.0)
	for i in 5:
		var at := knot + Vector3(2.6 + sin(i * 0.8 + t * 1.2) * 0.7, -i * 4.4, 3.0 + i * 0.6)
		pen.ball(at, Vector3(4.0 - i * 0.35, 3.4, 3.8 - i * 0.3), hair if i < 4 else card["ink"], i < 4)
	pen.group(head, 7.0)
	pen.ball(head + Vector3(0, 0, 0.6), Vector3(big, big * 0.95, big * 0.93), card["skin"])
	if cos(p._yaw) > -0.5:  # parted in the middle, with a band
		for side: float in [-1.0, 1.0]:
			pen.limb(head + Vector3(0, big * 0.86, 4.6), head + Vector3(side * big * 0.7, big * 0.9, 5.0), head + Vector3(side * big * 0.98, -1, 2.4), 2.8, 1.8, hair, false, false)
	pen.limb(head + Vector3(-big * 0.96, 5, -1), head + Vector3(0, big * 1.75, 0), head + Vector3(big * 0.96, 5, -1), 1.7, 1.7, card["band"], false)
	for side: float in [-1.0, 1.0]:
		p.eye(pen, head, Vector3(side * 4.5, 0.2, 8.8), Vector2(3.1, 3.9))
		pen.on_surface(head, Vector3(side * 6.8, -4.0, 7.4), Vector2(1.9, 1.2), card["cheek"])
	brows(pen, head + Vector3(0, -0.6, 0), big, -0.8, 1.0, hair)
	pen.on_surface(head, Vector3(0, -2.6, 9.8), Vector2(1.0, 0.8), card["cheek"])
	line_on(pen, head, Vector3(-2.0, -5.4, 8.4), Vector3(0, -6.2, 9), Vector3(2.0, -5.4, 8.4), 0.75)
	# A quill behind the ear.
	var quill := head + Vector3(-big * 0.9, 3, -1)
	pen.group(quill, 9.0)
	pen.limb(quill + Vector3(-3, 4, -2), quill + Vector3(-9, 9, -5), quill + Vector3(-11, 20, -8), 1.6, 0.6, Color("fffaf0"))
	pen.limb(quill + Vector3(-3, 4, -2), quill + Vector3(-5, 12, -5), quill + Vector3(-11, 20, -8), 1.4, 0.6, card["edge"], false)
	_map(p, pen, top, t, push, card)


## The map, from hand to hand. One half has no drawing any more.
func _map(p: CreaturePuppet, pen: PuppetPen, top: Vector3, t: float, push: float, card: Dictionary) -> void:
	var middle := top + Vector3(0, -12 - minf(push, 0.0) * 7.0 + maxf(push, 0.0) * 5.0 + sin(t * 1.4) * 0.5, 15 + push * 9.0)
	var across := Vector3(21, 0, 0)
	var up := Vector3(0, 9.5, 0)
	pen.group(middle, 3.0)
	pen.slab(middle - across + up, middle + across + up, middle + across - up, 0.8, card["paper"])
	for side: float in [-1.0, 1.0]:  # its rolled ends
		pen.limb(middle + across * side + up * 1.1, middle + across * side, middle + across * side - up * 1.1, 2.6, 2.6, card["paper"].darkened(0.1), false)
	if pen.depth_of(Vector3.BACK) > 0.15:
		var front := middle + Vector3(0, 0, 0.4)
		for isle: Vector4 in [Vector4(-13, 3, 4.0, 2.6), Vector4(-6.5, -3.6, 5.0, 2.8), Vector4(-14, -5, 2.0, 1.4), Vector4(-1.0, 4.4, 2.6, 1.8)]:
			pen.ball(front + Vector3(isle.x, isle.y, 0), Vector3(isle.z, isle.w, 0.1), card["land"], false, false)
		for i in 4:  # a wind rose, and its winds
			var a := i * PI / 4.0
			var out := Vector3(cos(a), sin(a), 0) * (3.6 if i % 2 == 0 else 2.2)
			pen.limb(front + Vector3(2.6, -4, 0) - out, front + Vector3(2.6, -4, 0), front + Vector3(2.6, -4, 0) + out, 0.45, 0.45, card["band"], false, false)
		pen.slab(front + Vector3(7.0, 8.6, 0), front + Vector3(18.5, 8.6, 0), front + Vector3(18.5, -8.6, 0), 0.2, WHITE, false)
		pen.slab(front + Vector3(4.6, 8.6, 0), front + Vector3(8.0, 8.6, 0), front + Vector3(8.0, 3.0, 0), 0.2, WHITE, false)
	for side: float in [-1.0, 1.0]:
		var hand := middle + across * side * 0.98 + Vector3(0, 3, 1.4)
		arm(pen, top + Vector3(side * 7.4, -3, 0), hand, Vector3(side * 7, -8, -2), 3.2, card["dress"], card["skin"], 1.5, 0.0)
