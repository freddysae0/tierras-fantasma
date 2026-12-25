extends "res://cartoon/bosses/robed.gd"
## The Lost Names: one shadow made of eight people, one of each people of the
## islands, and round it the letters that nobody puts together any more.

## Where each head is, how big, and what its people have.
const PEOPLE := [
	[Vector3(0, 68, 0), 10.0, "human"], [Vector3(-19, 56, 3), 11.5, "orc"],
	[Vector3(19, 57, 2), 9.5, "elf"], [Vector3(-29, 35, 6), 9.0, "goblin"],
	[Vector3(29, 35, 6), 10.5, "troll"], [Vector3(-11, 31, 17), 10.5, "dwarf"],
	[Vector3(12, 27, 18), 8.5, "gnome"], [Vector3(1, 49, 11), 9.5, "undead"],
]
## The strokes of each letter, in a square of one by one.
const LETTERS := {
	"A": [[-0.4, 0, 0, 1], [0, 1, 0.4, 0], [-0.22, 0.38, 0.22, 0.38]],
	"N": [[-0.35, 0, -0.35, 1], [-0.35, 1, 0.35, 0], [0.35, 0, 0.35, 1]],
	"L": [[-0.3, 1, -0.3, 0], [-0.3, 0, 0.35, 0]],
	"T": [[-0.4, 1, 0.4, 1], [0, 1, 0, 0]],
	"Z": [[-0.35, 1, 0.35, 1], [0.35, 1, -0.35, 0], [-0.35, 0, 0.35, 0]],
	"V": [[-0.4, 1, 0, 0], [0, 0, 0.4, 1]],
}


func body(_card: Dictionary) -> Vector2:
	return Vector2(72, 80)


func face(_card: Dictionary) -> Vector3:
	return Vector3(0, 54, 62)


func draw(p: CreaturePuppet, pen: PuppetPen, card: Dictionary) -> void:
	var t := now(p)
	var push := p._lunge()
	var rocking := rock(p)
	var dark: Color = card["dark"]
	pen.contact(Vector2(0, 0.5), Vector2(34, 14))
	pen.group(Vector3.ZERO, -4.0)
	pen.ball(Vector3(0, 10, 0), Vector3(31, 7, 26), dark, false)
	pen.limb(Vector3(0, 24, 0), Vector3(rocking.x, 36, 0), Vector3(rocking.x, 56 + rocking.y, push * 7.0), 23.0, 13.0, dark)
	for i in 5:  # it spills over the floor
		var a := TAU * i / 5.0 + 0.3
		var out := Vector3(sin(a), 0, cos(a))
		var from := out * 22.0 + Vector3(0, 9, 0)
		pen.limb(from, from + out * 9.0 + Vector3(0, -3, 0), from + out * (13.0 + sin(t * 1.7 + i * 2.0) * 3.0) + Vector3(0, -6, 0), 6.0, 1.4, dark, false)
	var shades := [card["shade"], card["shade_2"], card["shade_3"]]
	for i in PEOPLE.size():
		var at: Vector3 = PEOPLE[i][0]
		# They push each other to come out, and all at once in the blow.
		at += Vector3(sin(t * 1.3 + i * 1.9) * 1.3, sin(t * 1.9 + i * 2.3) * 1.4 + rocking.y, 0) + rocking * Vector3(at.y / 50.0, 0, 0)
		at += Vector3(at.x * 0.1, -2.0, 9.0) * push * (at.y / 45.0)
		_person(p, pen, at, PEOPLE[i][1], PEOPLE[i][2], shades[i % 3], i, card)
	for side: float in [-1.0, 1.0]:  # hands that ask, and grab
		var from := Vector3(side * 25, 20, 2)
		var hand := from + Vector3(side * (13 - absf(push) * 5.0), 6 + sin(t * 1.6 + side) * 3.0 - minf(push, 0.0) * 14.0, 4 + push * 20.0)
		arm(pen, from, hand, Vector3(side * 4, -9, 0), 4.2, dark, dark, 0.8, 6.0)
		for i: float in [-0.7, 0.7]:
			pen.limb(hand, hand + Vector3(i * 3.0, 3, 1), hand + Vector3(i * 5.0, 7, 2), 1.9, 1.0, dark, false)
	_letters(p, pen, t, push, card)


func _person(p: CreaturePuppet, pen: PuppetPen, at: Vector3, big: float, who: String, color: Color, i: int, card: Dictionary) -> void:
	pen.group(at, 1.0)
	var root := at * Vector3(0.6, 1, 0.5) + Vector3(0, -big * 1.8, 0)
	pen.limb(at, at + Vector3(0, -big, 0), Vector3(root.x, maxf(root.y, 9.0), root.z), big * 0.62, big * 0.9, card["dark"], false)
	for side: float in [-1.0, 1.0]:
		var ear := at + Vector3(side * big * 0.8, big * 0.1, 0)
		match who:
			"elf": pen.limb(ear, ear + Vector3(side * 3, 2, -1), ear + Vector3(side * 7, 10, -3), 2.8, 0.6, color, false)
			"goblin": pen.limb(ear, ear + Vector3(side * 5, 2, -1), ear + Vector3(side * 11, 3, -2), 4.2, 0.6, color, false)
			"troll": pen.limb(ear + Vector3(-side * 2, 5, 0), ear + Vector3(side * 1, 10, 0), ear + Vector3(-side * 2, 14, 1), 2.8, 0.8, color, false)
			"human", "undead": pen.ball(ear, Vector3(2.0, 2.6, 2.0), color, false)
	match who:
		"gnome": pen.limb(at + Vector3(0, big * 0.5, 0), at + Vector3(0, big * 1.6, 0), at + Vector3(4, big * 2.1, -2), big * 0.85, 0.8, color, false)
		"dwarf": pen.limb(at + Vector3(0, -big * 0.4, big * 0.5), at + Vector3(0, -big, big), at + Vector3(0, -big * 1.7, big * 0.9), big * 0.8, 1.6, color, false)
		"human": pen.ball(at + Vector3(0, big * 0.85, -2), Vector3(big * 0.5, big * 0.45, big * 0.5), color, false)
	pen.ball(at, Vector3(big, big * 0.95, big * 0.95), color)
	if who == "orc":
		for side: float in [-1.0, 1.0]:
			pen.on_surface(at, Vector3(side * big * 0.4, -big * 0.46, big * 0.82), Vector2(1.4, 2.6), card["ink"])
	for side: float in [-1.0, 1.0]:
		var look := Vector3(side * big * 0.42, big * 0.1, big * 0.84)
		# Nobody looks out of them: they have no pupils.
		if p.blinking() or is_dead(p) or p.action.kind == UnitAction.Kind.HURT:
			line_on(pen, at, look + Vector3(-2, 0, 0), look + Vector3(0, -1, 0), look + Vector3(2, 0, 0), 0.7, card["ink"])
		else:
			pen.on_surface(at, look, Vector2(big * 0.25, big * (0.34 - 0.06 * (i % 3))), card["ink"])
	if who != "dwarf" and who != "orc":  # a mouth that starts to say something
		pen.on_surface(at, Vector3(0, -big * 0.42, big * 0.86), Vector2(big * 0.15, big * (0.12 + 0.24 * p._bite())), PuppetPen.INK)


func _letters(p: CreaturePuppet, pen: PuppetPen, t: float, push: float, card: Dictionary) -> void:
	var names: Array = LETTERS.keys()
	for i in names.size():
		var a := t * 0.45 + TAU * i / names.size()
		var far := 47.0 + push * 7.0
		var at := Vector3(sin(a) * far, 40.0 + sin(t * 1.2 + i * 1.7) * 5.0 + (i % 3 - 1) * 15.0 - maxf(0.0, cos(a)) * 24.0, cos(a) * far * 0.7)
		if is_dead(p):
			at.y = 26.0 + i * 8.0
		pen.group(at, 4.0)
		var on_screen := pen.project(at)
		var turn := sin(t * 0.9 + i) * 0.4
		for stroke: Array in LETTERS[names[i]]:
			var from := on_screen + (Vector2(stroke[0], 0.5 - stroke[1]) * 11.0).rotated(turn)
			var to := on_screen + (Vector2(stroke[2], 0.5 - stroke[3]) * 11.0).rotated(turn)
			pen.flat_limb(from, (from + to) / 2.0, to, 1.5, 1.3, card["ink"])
