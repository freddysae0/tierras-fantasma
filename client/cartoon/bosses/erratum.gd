extends "res://cartoon/bosses/boss_parts.gd"
## A misprint that came alive. It is all ink, and it is never the same thing:
## "form" is "spider", "quill", "blot" or "struck" (a quill broken in two and
## crossed out in red). The eyes do not match: that is how to tell it is a mistake.

const RED := Color("e8404a")


func body(card: Dictionary) -> Vector2:
	match String(card["form"]):
		"quill": return Vector2(38, 98)
		"blot": return Vector2(80, 40)
		"struck": return Vector2(52, 62)
	return Vector2(74, 52)


func face(card: Dictionary) -> Vector3:
	match String(card["form"]):
		"quill": return Vector3(0, 54, 44)
		"blot": return Vector3(0, 22, 52)
		"struck": return Vector3(0, 30, 44)
	return Vector3(0, 32, 48)


func fall_turn() -> float:
	return 0.0  # it runs over the page, whatever it was


func draw(p: CreaturePuppet, pen: PuppetPen, card: Dictionary) -> void:
	if is_dead(p) and sunk(p) > 0.75:
		_stain(p, pen, card)
		return
	match String(card["form"]):
		"quill": _quill(p, pen, card)
		"blot": _blot(p, pen, card)
		"struck": _struck(p, pen, card)
		_: _spider(p, pen, card)


## What is left on the floor: a stain with two crosses.
func _stain(p: CreaturePuppet, pen: PuppetPen, card: Dictionary) -> void:
	_puddle(pen, card, 34.0, 0.0)
	pen.group(Vector3.ZERO, 2.0)
	for side: float in [-1.0, 1.0]:
		var wide := 6.4 if side < 0.0 else 4.0
		var at := Vector2(side * 9.0, -1.0 - side * 2.0)
		pen.ellipse(at, Vector2(wide, wide * 0.8), card["eyes"], 0.0, false, true)
		for way: float in [-1.0, 1.0]:
			var arm := Vector2(wide * 0.55, wide * 0.45 * way)
			pen.flat_limb(at - arm, at, at + arm, 0.9, 0.9, PuppetPen.INK, false, false)


## Ink on the floor, with splashes round it.
static func _puddle(pen: PuppetPen, card: Dictionary, wide: float, t: float) -> void:
	pen.group(Vector3.ZERO, -60.0)
	for i in 9:
		var a := TAU * i / 9.0 + 0.2
		var far := wide * (0.72 + 0.24 * absf(sin(i * 2.7)) + 0.03 * sin(t * 2.0 + i))
		pen.ellipse(Vector2(cos(a) * far, sin(a) * far * 0.46), Vector2(wide * 0.26, wide * 0.15), card["color"], 0.0, false, true)
	pen.ellipse(Vector2.ZERO, Vector2(wide * 0.86, wide * 0.4), card["color"])
	for i in 3:
		var a := i * 2.2 + 0.5
		pen.ellipse(Vector2(cos(a), sin(a) * 0.46) * wide * 1.28, Vector2(3.0, 1.8) * (1.0 + 0.4 * i), card["color"], 0.0, false, true)


## One big, one small, one where it should not be.
func _eyes(p: CreaturePuppet, pen: PuppetPen, card: Dictionary, center: Vector3, deep: float, big: float) -> void:
	p.eye(pen, center, Vector3(-5.6 * big, 1.0 * big, deep), Vector2(6.4, 7.0) * big, card["eyes"])
	p.eye(pen, center, Vector3(6.0 * big, 2.6 * big, deep), Vector2(3.8, 4.4) * big, card["eyes"])
	p.eye(pen, center, Vector3(3.4 * big, 10.0 * big, deep * 0.82), Vector2(2.2, 2.5) * big, RED.lightened(0.5))


func _spider(p: CreaturePuppet, pen: PuppetPen, card: Dictionary) -> void:
	var t := now(p)
	var push := p._lunge()
	var ink: Color = card["color"]
	var flat := 1.0 - sunk(p) * 0.8
	var center := Vector3(0, (28.0 + p.breath() * 1.0 - push * 3.0) * flat, push * 11.0)
	pen.contact(Vector2(0, 0.5), Vector2(36, 18))
	for i in 4:
		for side: float in [-1.0, 1.0]:
			var a := lerpf(0.82, 2.5, i / 3.0) * side
			var phase := p._cycle() + i * PI + (PI if side > 0.0 else 0.0)
			var raised := maxf(0.0, cos(phase)) * 7.0 if p.moving else maxf(0.0, sin(t * 2.0 + i * 1.7 + side)) * 1.2
			var out := Vector3(sin(a), 0, cos(a))
			var tip := out * 37.0 + Vector3(0, 2.0 + raised, sin(phase) * 5.0 if p.moving else 0.0)
			if i == 0:  # the front ones go up, and stab
				tip += Vector3(0, maxf(-push, 0.0) * 24.0, push * 12.0)
			var knee := out * 27.0 + Vector3(0, (43.0 + raised) * flat, 0)
			pen.group(out * 20.0, -2.0)
			pen.limb(center + out * 9.0, knee, tip.lerp(knee, 0.16), 4.4, 3.0, ink)
			# Each leg ends in a nib.
			pen.limb(tip.lerp(knee, 0.2), tip.lerp(knee, 0.1), tip, 3.0, 0.5, card["nib"])
	var belly := center + Vector3(0, 6.0 * flat, -15.0)
	pen.group(belly, -1.0 + 32.0 * maxf(0.0, -cos(p._yaw)))
	pen.ball(belly, Vector3(17.5, 16.0 * flat + p.breath() * 0.4, 17.0), ink)
	# On its back, the mark of whoever corrects.
	for way: float in [-1.0, 1.0]:
		pen.on_surface(belly, Vector3(0, 11, -14), Vector2(1.9, 10.5), RED, way * 0.75)
	pen.on_surface(belly, Vector3(-8, 11, 6), Vector2(3.0, 2.0), card["shine"], -0.5)
	pen.group(center, 3.0 + 14.0 * maxf(0.0, cos(p._yaw)))
	pen.ball(center, Vector3(16.5, 14.5 * flat, 14.0), ink)
	pen.on_surface(center, Vector3(-8, 8, 7), Vector2(3.2, 1.8), card["shine"], -0.5)
	_eyes(p, pen, card, center + Vector3(0, 3.0, 0), 13.0, 1.05)
	_grin(p, pen, center, Vector3(0, -4.6, 12.4), 6.6)
	if not is_dead(p):
		drops(pen, t * 0.7, center + Vector3(5, -12, 6), 15.0, 1.8, ink)


## Crooked, with teeth like the ones of a saw.
func _grin(p: CreaturePuppet, pen: PuppetPen, center: Vector3, from: Vector3, wide: float) -> void:
	if seen(pen, from) < 0.3:
		return
	pen.on_surface(center, from, Vector2(wide, 2.1 + p._bite() * 3.5), Color("fff3dc"), 0.12)
	var at := pen.project(center + from)
	var tall := 1.6 + p._bite() * 2.6
	for i in 4:
		var x := lerpf(-wide * 0.62, wide * 0.62, i / 3.0) * seen(pen, from)
		pen.flat_limb(at + Vector2(x - 0.6, -tall), at + Vector2(x, 0), at + Vector2(x + 0.6, tall), 0.5, 0.5, PuppetPen.INK, false, false)


func _quill(p: CreaturePuppet, pen: PuppetPen, card: Dictionary) -> void:
	var t := now(p)
	var push := p._lunge()
	var ink: Color = card["color"]
	var down := sunk(p)
	# It writes standing: the nib stays and the feather draws circles.
	var lean := Vector3(sin(t * 1.3) * 5.0 + push * 6.0, -down * 30.0, cos(t * 1.3) * 3.0 + push * 20.0)
	var hop := absf(sin(p._cycle())) * 6.0 if p.moving else 0.0
	var nib := Vector3(0, 1.0 + hop, 0)
	var neck := Vector3(0, 21.0 + hop, 0) + lean * 0.15
	var middle := Vector3(0, 54.0 + hop, 0) + lean * 0.55
	var tip := Vector3(12, 97.0 + hop, -8) + lean * 1.3
	pen.contact(Vector2(0, 0.5), Vector2(16, 7))
	_puddle(pen, card, 15.0, t)
	pen.group(Vector3(0, 0, -1), -1.0)
	for i in 6:  # the barbs, that part where the wind wants
		for side: float in [-1.0, 1.0]:
			var along := neck.lerp(middle, i / 3.0) if i < 3 else middle.lerp(tip, (i - 3) / 3.2)
			var out := 20.0 * sin(PI * (0.26 + i * 0.11))
			var sway := sin(t * 2.4 + i * 0.7) * 1.4
			pen.limb(along + Vector3(0, 5, 0), along + Vector3(side * out * 0.7, 7, 0), along + Vector3(side * out + sway, 12.0 - i * 0.6, -2), 9.0, 5.0, ink if side < 0.0 else card["shine"].lerp(ink, 0.55))
	pen.limb(middle, middle.lerp(tip, 0.5) + Vector3(-2, 2, 0), tip, 9.0, 1.6, ink)
	pen.group(Vector3.ZERO, 1.0)
	pen.limb(neck + Vector3(0, -6, 0), middle + Vector3(-1, -4, 1), middle.lerp(tip, 0.8), 3.0, 0.8, card["shaft"])
	var body_at := neck.lerp(middle, 0.86)
	pen.group(body_at, 6.0)
	pen.ball(body_at, Vector3(12.5, 13.0, 9.0), ink)
	_eyes(p, pen, card, body_at + Vector3(0, -0.5, 0), 8.8, 0.86)
	_grin(p, pen, body_at, Vector3(0, -7.6, 7.6), 4.8)
	# The nib, with its slit and its hole.
	pen.group(nib, 3.0)
	pen.limb(neck + Vector3(0, 2, 0), neck.lerp(nib, 0.4), nib, 6.6, 0.6, card["nib"])
	var slit := pen.project(nib.lerp(neck, 0.55) + Vector3(0, 0, 2))
	if cos(p._yaw) > 0.0:
		pen.flat_limb(slit, slit.lerp(pen.project(nib), 0.4), pen.project(nib), 0.6, 0.4, PuppetPen.INK, false, false)
		pen.ellipse(slit, Vector2(1.5, 1.5), PuppetPen.INK)
	if push > 0.1:
		for side: float in [-1.0, 1.0]:  # it crosses things out
			var far := Vector3(side * 30.0 * push, 3, 22.0 * push)
			pen.group(far, 6.0)
			pen.limb(Vector3(0, 3, 4), far * 0.5 + Vector3(0, 6, 0), far, 1.6, 4.2 * push, ink)


func _blot(p: CreaturePuppet, pen: PuppetPen, card: Dictionary) -> void:
	var t := now(p)
	var push := p._lunge()
	var ink: Color = card["color"]
	var down := 1.0 - sunk(p) * 0.7
	pen.contact(Vector2(0, 0.5), Vector2(46, 22))
	_puddle(pen, card, 40.0, t)
	# Three syllables that cannot agree on staying together.
	for side: float in [-1.0, 1.0]:
		var split := 21.0 + sin(t * 1.9 + side) * 2.0 + maxf(push, 0.0) * 9.0
		var at := Vector3(side * split, 8.0 * down, 7.0)
		pen.group(at, 2.0)
		var high := (12.0 + side * 2.0 + sin(t * 2.7 + side) * 1.0) * down
		pen.ball(at, Vector3(12.0, high, 10.5), ink)
		pen.on_surface(at, Vector3(-5, high * 0.6, 6), Vector2(2.4, 1.5), card["shine"], -0.5)
		p.eye(pen, at, Vector3(side * 1.5, 2.5, 9.6), Vector2(4.4, 4.0) if side < 0.0 else Vector2(3.0, 4.6), card["eyes"])
	var center := Vector3(0, (14.0 - push * 2.0) * down, push * 8.0 - 3.0)
	var tall := (21.0 - push * 5.0 + p.breath() * 1.2) * down
	pen.group(Vector3.ZERO, 0.0)
	pen.ball(center, Vector3(21.0 + push * 3.0, tall, 17.0), ink)
	for i in 3:  # bubbles that rise and never let go
		var up := fmod(t * 0.45 + i * 0.37, 1.0)
		var bubble := center + Vector3((i - 1) * 9.0, tall * 0.82 + up * 6.0, -2)
		pen.ball(bubble, Vector3.ONE * (3.6 * sin(PI * up) + 0.6), ink)
	pen.on_surface(center, Vector3(-11, tall * 0.62, 9), Vector2(4.6, 2.6), card["shine"], -0.5)
	_eyes(p, pen, card, center + Vector3(0, 1, 0), 16.0, 1.05)
	_grin(p, pen, center, Vector3(0, -7.0, 15.4), 8.0)
	if push > 0.1:
		for i in 5:
			var a := lerpf(-1.2, 1.2, i / 4.0)
			var far := Vector3(sin(a), 0, cos(a)) * (30.0 + 18.0 * push) + Vector3(0, 9, 0)
			pen.group(far, 6.0)
			pen.ball(far, Vector3.ONE * (3.0 + i % 2 * 1.8) * push, ink)


func _struck(p: CreaturePuppet, pen: PuppetPen, card: Dictionary) -> void:
	var t := now(p)
	var push := p._lunge()
	var ink: Color = card["color"]
	var down := sunk(p)
	var shiver := sin(t * 23.0) * 0.5
	var nib := Vector3(-3.0, 1.0, 0)
	var center := Vector3(shiver, 31.0 - down * 20.0 + p.breath() * 0.6, 2.0 + push * 7.0)
	var fold := center + Vector3(-2.0, 21.0 - down * 14.0, -3.0)
	pen.contact(Vector2(0, 0.5), Vector2(24, 11))
	_puddle(pen, card, 24.0, t)
	pen.group(Vector3(0, 0, -1), -1.0)
	pen.limb(center, center + Vector3(-1, 10, -1), fold, 11.0, 7.0, ink)
	# The top half hangs from a thread, down to the floor.
	var bend := fold + Vector3(24.0, 13.0, 0)
	var tip := Vector3(38.0 + sin(t * 2.0) * 1.5, 8.0, 4.0 + push * 9.0)
	for i in 5:
		var u := 0.25 + i * 0.16
		var along := fold.lerp(bend, u).lerp(bend.lerp(tip, u), u)
		pen.limb(along, along + Vector3(7, 3, 0), along + Vector3(13.0 - i, -2.0 - i, 0), 5.6, 1.6, card["shine"].lerp(ink, 0.55))
		pen.limb(along, along + Vector3(-4, -3, 1), along + Vector3(-7.0, -11.0 + i, 1), 5.6, 1.6, ink)
	pen.limb(fold, bend, tip, 3.4, 1.0, card["shaft"])
	pen.group(fold, 2.0)
	for i in 3:  # splinters of the shaft
		pen.limb(fold + Vector3(-2, -3, 1), fold + Vector3(-4 + i * 3, 4, 1), fold + Vector3(-9 + i * 6, 11.0 + (i % 2) * 4.0, 1), 2.4, 0.5, card["shaft"])
	pen.group(nib, 3.0)
	pen.limb(center + Vector3(-1, -11, 0), center.lerp(nib, 0.7), nib, 6.8, 0.6, card["nib"])
	pen.group(center, 6.0)
	pen.ball(center, Vector3(17.0, 15.0 + p.breath() * 0.4, 12.0), ink)
	pen.on_surface(center, Vector3(-10, 10, 5), Vector2(3.2, 1.9), card["shine"], -0.5)
	# Crossed out: two strokes of red that somebody has pressed hard.
	var at := pen.project(center)
	for way: float in [-1.0, 1.0]:
		var far := Vector2(29.0, 17.0 * way)
		pen.flat_limb(at - far, at + Vector2(0, -3.0 * way), at + far, 1.4, 2.3, RED)
	_eyes(p, pen, card, center + Vector3(0, 2.0, 0), 11.6, 1.05)
	for side: float in [-1.0, 1.0]:
		brow(pen, center, Vector3(side * 6.5, 13.0, 10.0), side, 4.0, -2.2, 1.6, card["shine"])
	mouth(pen, center, Vector3(0, -5.6, 10.4), 4.6, -2.0, 0.5 + p._bite() * 0.6)
