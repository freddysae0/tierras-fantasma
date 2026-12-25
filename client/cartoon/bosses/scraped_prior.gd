extends "res://cartoon/bosses/robed.gd"
## What is left of the Prior: the same habit, cowl and half-moon knife as in
## scraper_prior.gd, but his own knife went over half of him. That half is bare
## parchment with a few lines, and crumbs of it float away.


func body(_card: Dictionary) -> Vector2:
	return Vector2(44, 90)


func face(_card: Dictionary) -> Vector3:
	return Vector3(0, 70, 38)


func draw(p: CreaturePuppet, pen: PuppetPen, card: Dictionary) -> void:
	var t := now(p)
	var push := p._lunge()
	var paper: Color = card["paper"]
	var glide := sin(p._cycle()) * 1.6 if p.moving else 0.0
	var top := Vector3(glide, 50.0 + rock(p).y, push * 7.0)
	pen.contact(Vector2(0, 0.5), Vector2(21, 9))
	robe(pen, Vector3(0, 1, 0), top, 18.5, 11.5, card["color"], card["over"])
	# In the group of the robe: his blank half goes round with him.
	_blank_half(pen, Vector3(0, 9.4, 0), Vector3(0, 9.4, 0), 18.6, 18.6, paper, 6.4)
	_blank_half(pen, Vector3(0, 17.6, 0), top, 16.4, 11.7, paper)
	for i in 5:  # the edge of the scraping is not straight
		var at := Vector3(top.x * i * 0.2, 9.0 + i * 8.5, 0)
		var seam := _seam(pen, 17.6 - i * 1.3) - (i % 2) * 2.4
		if absf(_blank_share(pen) - 0.5) < 0.42:
			pen.ball(at + _across(pen) * seam, Vector3(3.0, 4.2, 3.0), paper, false, false)
	if pen.depth_of(Vector3.BACK) > 0.12:  # what is left of the scapular
		pen.limb(top + Vector3(-4.4, -4, 9), Vector3(-5.4, 28, 15), Vector3(-5.6, 14, 16), 3.4, 4.4, card["over"], false, false)
	pen.group(top, 5.5)
	pen.ball(top + Vector3(0, 4, 0), Vector3(15, 7, 12), card["over"])
	_blank_half(pen, top + Vector3(0, 4, 0), top + Vector3(0, 4, 0), 14.4, 14.4, paper, 8.0)
	# Two holes right through him.
	for hole: Vector4 in [Vector4(-7, 31, 13.0, 3.4), Vector4(-9, 19, 15.0, 2.5)]:
		pen.group(Vector3(0, 0, hole.z * 0.5), 0.0)
		pen.on_surface(Vector3(0, hole.y, 0), Vector3(hole.x, 0, hole.z), Vector2(hole.w, hole.w * 1.3), paper, 0.4, true)
	_crumbs(p, pen, top, t, card)
	_knife(p, pen, card, top, push)
	_head(p, pen, card, top + Vector3(0, 20.0, 3.0 + push * 5.0), t)


## Where the right of the screen is, in his space.
static func _across(pen: PuppetPen) -> Vector3:
	return Vector3(cos(pen.yaw), 0, sin(pen.yaw))


## How much of his blank half we see: nothing from his right, all from his left.
static func _blank_share(pen: PuppetPen) -> float:
	return (1.0 - sin(pen.yaw)) / 2.0


## Where the scraping starts, on something round of radius [param r].
static func _seam(pen: PuppetPen, r: float) -> float:
	return r * sin(pen.yaw) * (1.0 if cos(pen.yaw) >= 0.0 else -1.0)


## The part of a cone (or of a ball [param tall] high) that has no colour.
static func _blank_half(pen: PuppetPen, low: Vector3, top: Vector3, wide: float, narrow: float, paper: Color, tall := 0.0) -> void:
	var share := _blank_share(pen)
	if share < 0.06:
		return
	var way := (1.0 if cos(pen.yaw) >= 0.0 else -1.0) * (1.0 - share)
	var side := _across(pen)
	if tall > 0.0:
		pen.ball(low + side * wide * way, Vector3(wide * share, tall, wide * share), paper, false, false)
		return
	pen.limb(low + side * wide * way, (low + side * wide * way + top + side * narrow * way) / 2.0, top + side * narrow * way, wide * share, narrow * share, paper, false, false)


func _crumbs(p: CreaturePuppet, pen: PuppetPen, top: Vector3, t: float, card: Dictionary) -> void:
	for i in 7:
		var life := fmod(t * 0.16 + i * 0.37, 1.0) if not is_dead(p) else i / 7.0
		var from := Vector3(17.0 - i * 0.7, 14.0 + i * 8.0, (i % 3 - 1) * 6.0)
		var at := from + Vector3(life * 15.0 + sin(t * 2.0 + i) * 1.5, life * 13.0, 0)
		var half := (3.4 - (i % 3) * 0.7) * (1.0 - life * 0.75)
		var a := t * 0.8 + i
		var u := Vector3(cos(a), sin(a), 0) * half
		var v := Vector3(-sin(a), cos(a), 0) * half
		pen.group(at + top * Vector3(0, 0, 1), 1.0)
		pen.slab(at - u + v, at + u + v, at + u - v, 0.5, card["paper"] if i % 3 > 0 else card["color"])


func _knife(p: CreaturePuppet, pen: PuppetPen, card: Dictionary, top: Vector3, push: float) -> void:
	var paper: Color = card["paper"]
	var grip := top + Vector3(-27, -15 - minf(push, 0.0) * 12.0 + maxf(push, 0.0) * 1.0, 11 + push * 11.0)
	var way := Vector3(-0.1, 1.0 - maxf(push, 0.0) * 1.35, push).normalized()
	var across := Vector3(way.y, -way.x, 0).normalized() if push < 0.4 else Vector3.RIGHT
	var butt := grip - way * minf(28.0, grip.y / way.y if way.y > 0.05 else 18.0)
	var end := grip + way * 30.0
	var bow := end + way * 11.0
	pen.group(grip, 9.0)
	pen.limb(butt, grip, end, 2.3, 2.6, card["wood"])
	pen.limb(bow, bow - across * 15.0 + way * 1.5, bow - across * 22.0 - way * 13.0, 8.0, 0.7, card["iron"])
	# The other horn broke off: its place is still drawn.
	pen.limb(bow, bow + across * 5.0 + way * 1.0, bow + across * 8.0, 8.0, 5.0, card["iron"])
	pen.limb(bow + across * 9.0 + way * 2.0, bow + across * 8.0, bow + across * 13.0 - way * 1.0, 3.4, 2.4, paper, false)
	pen.limb(bow + across * 18.0 - way * 6.0, bow + across * 20.0 - way * 9.0, bow + across * 21.0 - way * 13.0, 2.2, 0.8, paper, false)
	pen.limb(end - way, end + way * 4.0, bow - way * 3.0, 3.4, 4.6, card["gold"])
	arm(pen, top + Vector3(-11, 2, 1), grip, Vector3(-6, -5, 1), 5.4, card["color"], card["skin"], 1.2, 10.0)
	# The blank arm is only its line, and it does not reach the hand.
	var hand := top + Vector3(19, -15 + sin(now(p) * 1.4) * 1.5 + maxf(push, 0.0) * 9.0, 9 + push * 9.0)
	pen.group((top + hand) / 2.0 + Vector3(6, 0, 0), 5.0)
	pen.limb(top + Vector3(11, 2, 1), top + Vector3(19, -5, 3), hand + Vector3(1, 6, 0), 5.2, 5.6, paper, false)
	for i in 3:
		pen.limb(hand + Vector3(i * 2.4 - 2.4, -2, 0), hand + Vector3(i * 2.6 - 2.6, -4, 1), hand + Vector3(i * 3.0 - 3.0, -7, 1), 1.4, 0.9, paper, false)


func _head(p: CreaturePuppet, pen: PuppetPen, card: Dictionary, head: Vector3, t: float) -> void:
	var paper: Color = card["paper"]
	var skin: Color = card["skin"]
	pen.group(head, 7.0)
	pen.limb(head + Vector3(0, 5, -2), head + Vector3(0, 19, -4), head + Vector3(0, 23, -17), 11.0, 0.9, card["over"])
	pen.ball(head, Vector3(13.6, 13.6, 12.6), card["over"])
	_blank_half(pen, head, head, 13.2, 13.2, paper, 12.6)
	if pen.depth_of(Vector3.BACK) > 0.0:
		pen.on_surface(head, Vector3(0, -1.0, 11.0), Vector2(10.4, 11.0), skin.darkened(0.45), 0.0, true)
		pen.on_surface(head, Vector3(0, -2.4, 11.6), Vector2(9.0, 9.4), skin)
		pen.on_surface(head, Vector3(5.0, -2.0, 11.2), Vector2(5.6, 9.6), paper)
		pen.on_surface(head, Vector3(0.6, -7.4, 11.4), Vector2(2.6, 3.0), paper)
	# One eye is his. The other is the hole where it was.
	var left := Vector3(-4.4, 0.2, 11.6)
	pen.on_surface(head, left + Vector3(0, -0.8, 0), Vector2(4.1, 4.4), skin.darkened(0.25))
	p.eye(pen, head, left, Vector2(3.4, 3.7), card["eyes"])
	line_on(pen, head, left + Vector3(-3.6, 5.8, -0.5), left + Vector3(0, 4.8, 0.4), left + Vector3(3.6, 2.6, 0.4), 1.4, Color("f2ede4"))
	pen.on_surface(head, Vector3(4.8, 0.2, 11.8), Vector2(3.3, 3.6), card["void"], 0.0, true)
	line_on(pen, head, Vector3(4.8, -4.0, 11), Vector3(5.0, -6.0, 11), Vector3(4.4, -9.0 - sin(t * 2.0), 10), 0.7, card["void"])
	if pen.depth_of(Vector3.BACK) > -0.2:
		var nose := head + Vector3(-0.8, -1.5, 11.5)
		pen.limb(nose, nose + Vector3(0, -0.5, 5), nose + Vector3(0, -5.0, 5.0), 1.6, 1.9, skin)
	line_on(pen, head, Vector3(-4.0, -9.2, 10), Vector3(-1.5, -8.0, 11), Vector3(1.0, -8.6, 11), 0.8)
