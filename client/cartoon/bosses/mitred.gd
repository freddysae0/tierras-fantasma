extends "res://cartoon/bosses/robed.gd"
## The bishops of the Seventh City. They share a robe and a mitre; the "sin" of
## their card gives each one another shape: Avarice is thin and tall, Wrath as
## wide as a door, Envy all neck, Sloth a puddle, and he who forgot his, light.


func body(card: Dictionary) -> Vector2:
	return Vector2(float(card["wide"]) * 2.0 + 10.0, float(card["tall"]) + float(card["head"]) * 2.0 + float(card["hat"]))


func face(card: Dictionary) -> Vector3:
	var big: float = card["head"]
	return Vector3(0, float(card["tall"]) + big * 1.4 + float(card.get("neck", 0.0)), big * 4.0)


func draw(p: CreaturePuppet, pen: PuppetPen, card: Dictionary) -> void:
	var t := now(p)
	var push := p._lunge()
	var wide: float = card["wide"]
	var tall: float = card["tall"]
	var big: float = card["head"]
	var top := Vector3(0, tall, float(card.get("lean", 0.0)) + push * 6.0) + rock(p) * Vector3(1.4, 1, 1)
	pen.contact(Vector2(0, 0.5), Vector2(wide * 1.1, wide * 0.45))
	if card["sin"] != "sloth":  # his feet are somewhere under there
		shoes(p, pen, wide, card["shoes"])
	robe(pen, Vector3(0, 1, 0), top, wide, card["narrow"], card["robe"], card["trim"])
	_band(pen, top, wide, card)
	match card["sin"]:
		"avarice": _avarice(p, pen, top, big, t, push, card)
		"wrath": _wrath(p, pen, top, big, t, push, card)
		"envy": _envy(p, pen, top, big, t, push, card)
		"sloth": _sloth(p, pen, top, big, t, push, card)
		_: _forgotten(p, pen, top, big, t, push, card)


## The strip down the front, and the short cape over the shoulders.
func _band(pen: PuppetPen, top: Vector3, wide: float, card: Dictionary) -> void:
	var narrow: float = card["narrow"]
	pen.group(top, 1.0)
	pen.ball(top + Vector3(0, -narrow * 0.25, 0), Vector3(narrow * 1.25, narrow * 0.62, narrow * 1.12), card["cape"])
	if pen.depth_of(Vector3.BACK) < 0.1:
		return
	pen.group(Vector3(0, 0, wide * 0.7), -wide * 0.5)
	var from := top + Vector3(0, -narrow * 0.4, narrow * 0.9)
	var low := Vector3(0, wide * 0.42 + 4.0, wide * 0.93)
	pen.limb(from, Vector3(0, wide * 0.95, wide * 0.92), low, minf(narrow * 0.2, 2.2), minf(narrow * 0.34, 3.2), card["trim"], false, false)


func _plain_head(pen: PuppetPen, head: Vector3, big: float, card: Dictionary, lean := Vector3.ZERO) -> void:
	pen.group(head, 7.0)
	for side: float in [-1.0, 1.0]:
		pen.ball(head + Vector3(side * big * 0.98, -big * 0.1, 0), Vector3(big * 0.24, big * 0.3, big * 0.22), card["skin"], false)
	pen.ball(head, Vector3(big, big * 0.96, big * 0.95), card["skin"])
	mitre(pen, head, big, card["hat"], card["mitre"], card["trim"], lean)


# --- Avarice: he counts, he hides, he never lets go of the chest ----------------------

func _avarice(p: CreaturePuppet, pen: PuppetPen, top: Vector3, big: float, t: float, push: float, card: Dictionary) -> void:
	var head := top + Vector3(sin(t * 1.3) * 1.2, 8.5, 6.0 + push * 4.0)
	pen.group((top + head) / 2.0, 3.0)
	pen.limb(top + Vector3(0, -2, 0), top + Vector3(0, 6, -1), head, 5.0, 4.6, card["skin"])
	ribbons(pen, head, big, 17.0, card["trim"], sin(t * 1.6) * 2.0)
	pen.group(head, 7.0)
	for side: float in [-1.0, 1.0]:
		pen.limb(head + Vector3(side * big * 0.8, 0, 0), head + Vector3(side * big * 1.2, 1, 0), head + Vector3(side * big * 1.55, 4, -2), 2.8, 0.8, card["skin"], false)
	pen.ball(head, Vector3(big * 0.92, big * 1.02, big * 0.92), card["skin"])
	pen.ball(head + Vector3(0, -big * 0.75, big * 0.3), Vector3(big * 0.42, big * 0.55, big * 0.45), card["skin"], false)
	# His mitre is a pile of coins that he does not trust to anybody.
	var high: float = card["hat"]
	var coins := 6
	for i in coins:
		var at := head + Vector3(sin(t * 1.3 + i * 0.5) * i * 0.35, big * 0.9 + i * high / coins, sin(i * 2.4) * 0.7)
		pen.ball(at, Vector3(big * (0.98 - i * 0.12), high / coins * 0.62, big * (0.94 - i * 0.12)), card["trim"] if i % 2 == 0 else card["coin"], i % 2 == 0, true)
	pen.ball(head + Vector3(sin(t * 1.3 + 3.0) * 2.1, big * 0.9 + high + 1.0, 0), Vector3.ONE * 2.6, card["gem"], false)
	for side: float in [-1.0, 1.0]:
		var at := Vector3(side * big * 0.48, big * 0.24, big * 0.74)
		p.eye(pen, head, at, Vector2(big * 0.3, big * 0.3), Color("fff2b0"))
	brows(pen, head + Vector3(0, -big * 0.12, 0), big, 1.0, 1.3)
	pen.group(head + Vector3(0, 0, big), 7.0)
	if cos(p._yaw) > -0.3:
		var nose := head + Vector3(0, -big * 0.22, big * 0.85)
		pen.limb(nose, nose + Vector3(0, 0, 5), nose + Vector3(0, -5, 6), 2.6, 2.0, card["skin"])
	line_on(pen, head, Vector3(-3.6, -big * 0.7, 6), Vector3(0, -big * 0.76, 7.4), Vector3(4.2, -big * 0.56, 6), 0.8)
	# The chest: he hits with it, and picks up what falls.
	var chest := top + Vector3(0, -15 - minf(push, 0.0) * 9.0 + maxf(push, 0.0) * 3.0, 17 + push * 11.0)
	pen.group(chest, 4.0)
	box(pen, chest, Vector3(11, 6, 7), card["wood"], card["wood"], card["wood"], 1.6)
	for x: float in [-6.0, -1.5, 3.0, 6.5]:
		pen.ball(chest + Vector3(x, 7.5 + sin(x) * 1.2, 0.5), Vector3(4.0, 3.6, 4.4), card["trim"], true)
	if pen.depth_of(Vector3.BACK) > 0.15:
		var front := chest + Vector3(0, 0, 7.2)
		pen.limb(front + Vector3(-10, 3.4, 0), front + Vector3(0, 3.4, 0), front + Vector3(10, 3.4, 0), 1.3, 1.3, card["trim"], false, false)
		pen.ball(front + Vector3(0, 0.5, 0), Vector3(2.8, 3.2, 0.6), card["trim"], false, false)
		pen.ball(front + Vector3(0, 0.3, 0), Vector3(0.9, 1.4, 0.6), PuppetPen.INK, false, false)
	for side: float in [-1.0, 1.0]:
		var hand := chest + Vector3(side * 11.5, 1, 4)
		arm(pen, top + Vector3(side * 8, -2, 0), hand, Vector3(side * 9, -2, 0), 3.8, card["robe"], card["skin"], 1.4, 5.0)
		for i in 3:
			var from := hand + Vector3(0, 1.5 - i * 2.0, 1)
			pen.limb(from, from + Vector3(0, 0.5, 4), from + Vector3(-side * 5, 0, 5), 1.2, 0.9, card["skin"], false)


# --- Wrath: all shoulders, with his mitre on fire ---------------------------------------

func _wrath(p: CreaturePuppet, pen: PuppetPen, top: Vector3, big: float, t: float, push: float, card: Dictionary) -> void:
	var shake := 0.0 if is_dead(p) else sin(t * 23.0) * 0.4
	var head := top + Vector3(shake, big * 0.72, 7.0 + push * 3.0)
	pen.group(head, 6.0)
	for i in 5:  # it burns behind the mitre
		var a := (i - 2) * 0.42
		var root := head + Vector3(sin(a) * big * 0.7, big * 0.7, -2)
		var flick := sin(t * (7.0 + i) + i * 2.0) * 2.0
		pen.limb(root, root + Vector3(sin(a) * 12 + flick, 11, -3), root + Vector3(sin(a) * 17 - flick, 28.0 - absf(a) * 9.0 + flick, -5), 6.2, 0.7, card["fire"] if i % 2 == 0 else card["fire_2"], false)
	_plain_head(pen, head, big, card)
	for side: float in [-1.0, 1.0]:
		p.eye(pen, head, Vector3(side * big * 0.4, big * 0.12, big * 0.84), Vector2(big * 0.24, big * 0.26))
	brows(pen, head + Vector3(0, -big * 0.16, 0), big, 1.7, 2.0)
	var roar := maxf(p._bite(), 0.25)
	pen.on_surface(head, Vector3(0, -big * 0.5, big * 0.82), Vector2(big * 0.46, big * 0.12 + big * 0.24 * roar), Color("6b1626"), 0.0, true)
	for x: float in [-0.26, 0.0, 0.26]:
		pen.on_surface(head, Vector3(x * big, -big * 0.42, big * 0.86), Vector2(big * 0.11, big * 0.1), Color.WHITE)
	# Two fists that weigh more than he does: up first, and then the floor shakes.
	for side: float in [-1.0, 1.0]:
		var fist := top + Vector3(side * (26 - absf(push) * 8.0), -17 - minf(push, 0.0) * 42.0 - maxf(push, 0.0) * 8.0, 8 + push * 14.0)
		arm(pen, top + Vector3(side * 15, -3, 0), fist, Vector3(side * 9, 3, 0), 7.0, card["robe"], card["glove"], 1.1, 6.0)
		pen.ball(fist, Vector3(9.4, 8.6, 9.0), card["glove"])
		for i in 3:
			pen.on_surface(fist, Vector3((i - 1) * 4.0, -1.5, 8), Vector2(0.8, 2.6), PuppetPen.INK)


# --- Envy: he looks at himself in a glass and still looks at you ---------------------------

func _envy(p: CreaturePuppet, pen: PuppetPen, top: Vector3, big: float, t: float, push: float, card: Dictionary) -> void:
	var wave := sin(t * 1.5) * 3.0
	var head := top + Vector3(7.0 + wave, float(card["neck"]) - absf(push) * 6.0, 6.0 + push * 17.0)
	pen.group((top + head) / 2.0, 3.0)
	pen.limb(top + Vector3(0, -3, 0), top + Vector3(-13 - wave, 12, 0), head + Vector3(0, -3, -1), 5.4, 4.4, card["skin"])
	var tilt := Vector3(6, 0, -2)
	ribbons(pen, head, big, 20.0, card["trim"], wave)
	_plain_head(pen, head, big, card, tilt)
	# The mitre has an eye too: with two it was not enough.
	var third := head + Vector3(2.5, big * 0.8 + float(card["hat"]) * 0.42, big * 0.6)
	p.eye(pen, third, Vector3(0, 0, 2.6), Vector2(3.4, 3.0), Color("fff2b0"))
	for side: float in [-1.0, 1.0]:
		var at := Vector3(side * big * 0.45, big * 0.12, big * 0.82)
		p.eye(pen, head, at, Vector2(big * 0.38, big * 0.44), Color("fff2b0"))
		# Heavy lids: he looks askance.
		if not is_dead(p):
			pen.on_surface(head, at * 1.02 + Vector3(0, big * 0.36, 0), Vector2(big * 0.42, big * 0.17), card["skin"].darkened(0.14), side * 0.25)
	line_on(pen, head, Vector3(-3.0, -big * 0.72, 7), Vector3(0, -big * 0.56, 8), Vector3(3.4, -big * 0.76, 7), 0.8)
	var hand := top + Vector3(-17, 3 + push * 5.0, 9 + push * 13.0)
	pen.group(hand, 5.0)
	var glass := hand + Vector3(-3, 15, 1)
	pen.limb(hand + Vector3(0, -4, 0), hand, glass, 1.8, 1.8, card["trim"])
	disc(pen, glass, Vector3.BACK, 9.5, 2.0, 2.2, card["trim"], card["glass"])
	if pen.depth_of(Vector3.BACK) > 0.2:
		var shine := glass + Vector3(0, 0, 2.6)
		pen.limb(shine + Vector3(-4, 1, 0), shine + Vector3(-2, 4, 0), shine + Vector3(1.5, 5, 0), 0.9, 0.9, Color.WHITE, false, false)
	arm(pen, top + Vector3(-7, -2, 0), hand, Vector3(-3, -7, 0), 3.6, card["robe"], card["skin"], 1.6, 6.0)
	arm(pen, top + Vector3(7, -2, 0), top + Vector3(12, -13, 9), Vector3(6, 0, 0), 3.6, card["robe"], card["skin"], 1.6, 3.0)


# --- Sloth: he is melting over his pillow ---------------------------------------------------

func _sloth(p: CreaturePuppet, pen: PuppetPen, top: Vector3, big: float, t: float, push: float, card: Dictionary) -> void:
	var nod := (sin(t * 1.1) * 0.5 + 0.5) * 2.4
	for i in 5:  # what has already run over the floor
		var a := [0.5, -0.7, 1.7, -1.8, 3.0][i] as float
		var out := Vector3(sin(a), 0, cos(a)) * (float(card["wide"]) * 0.86)
		pen.group(Vector3.ZERO, -1.0)
		pen.ball(out + Vector3(0, 4.2, 0), Vector3(14.5, 3.0, 11.0), card["trim"], false)
		pen.ball(out + Vector3(0, 5.6, 0), Vector3(14.0, 3.0, 10.6), card["robe"], false)
	var pillow := top + Vector3(3, 1.0 - nod * 0.5, 9 + push * 8.0)
	pen.group(pillow, 5.0)
	for side: float in [-1.0, 1.0]:
		for way: float in [-1.0, 1.0]:
			pen.ball(pillow + Vector3(side * 19, way * 4.2, 0), Vector3(2.8, 2.8, 2.8), card["trim"], false)
	pen.ball(pillow, Vector3(21, 7.2, 10), card["pillow"])
	var head := pillow + Vector3(2.0 - nod * 0.4, 9.0 - nod, 1.0)
	pen.group(head, 8.0)
	pen.ball(head, Vector3(big * 1.1, big * 0.9, big), card["skin"])
	# The mitre gave up long ago.
	var base := head + Vector3(-1, big * 0.72, -1)
	var fold := base + Vector3(-5, float(card["hat"]) * 0.95, -1)
	var tip := base + Vector3(-19, float(card["hat"]) * 0.25 - nod, 2)
	pen.limb(base + Vector3(-1, big * 0.5, 0), fold + Vector3(0, 6, 0), tip, big * 0.8, 3.0, card["mitre"])
	pen.ball(tip + Vector3(-1, -2, 0), Vector3.ONE * 3.4, card["trim"], false)
	pen.ball(base, Vector3(big * 0.98, big * 0.24, big * 0.9), card["trim"], false)
	for side: float in [-1.0, 1.0]:
		var at := Vector3(side * big * 0.45, big * 0.06, big * 0.84)
		p.eye(pen, head, at, Vector2(big * 0.27, big * 0.3))
		if not is_dead(p) and not p.blinking():
			pen.on_surface(head, at * 1.03 + Vector3(0, big * (0.16 - 0.03 * nod), 0), Vector2(big * 0.32, big * 0.22), card["skin"].darkened(0.1))
			line_on(pen, head, at * 1.05 + Vector3(-big * 0.28, -0.4, 0), at * 1.05 + Vector3(0, -0.6, 0), at * 1.05 + Vector3(big * 0.28, -0.4, 0), 0.7)
	pen.on_surface(head, Vector3(-1, -big * 0.6, big * 0.8), Vector2(2.2, 1.4 + p._bite() * 3.0 + nod * 0.4), Color("5b2f56"))
	if not is_dead(p) and pen.depth_of(Vector3.BACK) > 0.0:  # a bubble at his nose
		var bubble := 1.6 + nod * 1.1
		pen.on_surface(head, Vector3(2 + bubble * 0.6, -big * 0.34, big * 0.95), Vector2(bubble, bubble), Color("bfeaff"), 0.0, true)
		pen.on_surface(head, Vector3(1.4 + bubble * 0.5, -big * 0.26, big * 0.99), Vector2(bubble, bubble) * 0.26, Color.WHITE)
	# He strikes by letting an arm fall.
	for side: float in [-1.0, 1.0]:
		var hand := top + Vector3(side * 25, -14 - minf(push, 0.0) * 22.0, 11 + maxf(push, 0.0) * 20.0)
		arm(pen, top + Vector3(side * 11, -4, 0), hand, Vector3(side * 5, 4, 0), 5.0, card["robe"], card["skin"], 1.5, 4.0)


# --- He who forgot: "memory" goes from 1 (nothing) to 4 (pride) --------------------------------

func _forgotten(p: CreaturePuppet, pen: PuppetPen, top: Vector3, big: float, t: float, push: float, card: Dictionary) -> void:
	var memory := int(card["memory"])
	var proud := memory >= 4
	var head := top + Vector3(0, big * 1.05 + (3.0 if proud else 0.0), 3.0 + push * 3.0)
	_halo(pen, head + Vector3(0, big * 0.5, -big * 0.9), memory, t, card)
	if not is_dead(p):
		pen.glow(pen.project(head + Vector3(0, -4, 0)), Vector2(52, 56) * (1.0 + p.breath() * 0.03), Color(card["light"], 0.15))
	# What comes back to him climbs up the white cloth.
	if memory > 1:
		var foot := Vector3(0, float(card["wide"]) * 0.92 + 1.0, 0)
		pen.group(Vector3.ZERO, 0.5)
		for i in 9 if not proud else 0:  # like damp, from the hem
			var a := TAU * i / 9.0
			var up := (3.0 + (i * 5 % 4) * 1.6) * (1.0 if memory == 2 else 2.3)
			var out := Vector3(sin(a), 0, cos(a)) * (float(card["wide"]) * (0.94 if memory == 2 else 0.84))
			pen.on_surface(Vector3(0, 10.0 + up, 0), out, Vector2(5.4, up + 2.0), card["stain"])
		for i in 15 if proud else 0:
			var a := i * 2.4
			var high := fmod(i * 5.3, 6.0 + memory * 7.0) - 9.0
			pen.on_surface(foot + Vector3(0, high, 0), Vector3(sin(a), 0, cos(a)) * (float(card["wide"]) * 0.9 - maxf(high, 0.0) * 0.35), Vector2(3.4, 2.6 + (i % 3)), card["stain"])
	_plain_head(pen, head, big, card)
	for side: float in [-1.0, 1.0]:
		var at := Vector3(side * big * 0.44, big * 0.06, big * 0.84)
		if memory == 1 and not is_dead(p):  # he smiles with his eyes shut
			line_on(pen, head, at + Vector3(-2.8, -0.6, 0), at + Vector3(0, 3.4, 0), at + Vector3(2.8, -0.6, 0), 0.95)
		else:
			p.eye(pen, head, at, Vector2(big * 0.27, big * 0.34))
			if proud and not is_dead(p) and not p.blinking():
				pen.on_surface(head, at * 1.03 + Vector3(0, big * 0.24, 0), Vector2(big * 0.32, big * 0.18), card["skin"].darkened(0.1))
		pen.on_surface(head, Vector3(side * big * 0.66, -big * 0.3, big * 0.7), Vector2(2.0, 1.3), card["cheek"])
	brows(pen, head, big, [-0.5, -0.9, -1.5, 1.0][memory - 1], 1.2, card["brow"])
	line_on(pen, head, Vector3(-3.2, -big * [0.42, 0.52, 0.62, 0.62][memory - 1], 7.4), Vector3(0, -big * [0.68, 0.58, 0.48, 0.56][memory - 1], 8.4), Vector3(3.2, -big * [0.42, 0.52, 0.62, 0.42][memory - 1], 7.4), 0.85)
	_blessing(pen, top, push, t, proud, card)


func _halo(pen: PuppetPen, at: Vector3, memory: int, t: float, card: Dictionary) -> void:
	pen.group(at, -4.0)
	var proud := memory >= 4
	var r := 21.0 if proud else 18.0
	if proud:
		for i in 13:  # rays like the tail of a peacock
			var a := (i - 6) / 6.0 * 2.0
			var out := Vector3(sin(a), cos(a), 0)
			var far := (43.0 if i % 2 == 0 else 35.0) + sin(t * 2.0 + i) * 1.0
			pen.limb(at + out * r, at + out * (r + 6.0), at + out * far, 4.2, 0.9 if i % 2 == 1 else 2.4, card["trim"] if i % 2 == 0 else card["stain"])
	disc(pen, at, Vector3.BACK, r, 1.8, 3.0, card["trim"], card["light"])
	if memory == 2 or memory == 3:  # it cracks
		var front := at + Vector3(0, 0, 2.6 * signf(pen.depth_of(Vector3.BACK)))
		if absf(pen.depth_of(Vector3.BACK)) > 0.25:
			for i in memory - 1:
				var side := 1.0 if i == 0 else -1.0
				pen.limb(front + Vector3(side * 13, 13, 0), front + Vector3(side * 7, 12, 0), front + Vector3(side * 9, 4, 0), 0.9, 0.7, card["stain"], false, false)
				pen.limb(front + Vector3(side * 9, 4, 0), front + Vector3(side * 13, 2, 0), front + Vector3(side * 11, -5, 0), 0.7, 0.5, card["stain"], false, false)


## The book in one hand has nothing written; the other blesses, until it points.
func _blessing(pen: PuppetPen, top: Vector3, push: float, t: float, proud: bool, card: Dictionary) -> void:
	var narrow: float = card["narrow"]
	var hand := top + Vector3(-21 - (3.0 if proud else 0.0), 3 + sin(t * 1.4) * 1.5 - push * 9.0, 9 + push * 14.0)
	arm(pen, top + Vector3(-narrow * 0.8, -3, 0), hand, Vector3(-5, -8, 0), 4.2, card["robe"], card["skin"], 1.9, 6.0)
	for i in 2:
		pen.limb(hand, hand + Vector3(i * 2.0 - 1.0, 4, 1), hand + Vector3(i * 2.4 - 1.2, 8, 1), 1.6, 1.3, card["skin"], false)
	var book := top + Vector3(15, -9 + sin(t * 1.4 + 1.0), 11)
	pen.group(book, 5.0)
	for side: float in [-1.0, 1.0]:
		pen.slab(book + Vector3(0, 5, 0), book + Vector3(side * 8, 7, 2), book + Vector3(side * 8, -4, 4), 0.8, card["paper"])
	pen.limb(book + Vector3(0, 5, 0.4), book + Vector3(0, 0, 1), book + Vector3(0, -5.6, 2), 0.6, 0.6, PuppetPen.INK, false, false)
	arm(pen, top + Vector3(narrow * 0.8, -3, 0), book + Vector3(0, -6, 0), Vector3(6, -6, 0), 4.2, card["robe"], card["skin"], 1.9, 3.0)
