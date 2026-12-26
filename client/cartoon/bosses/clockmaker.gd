extends "res://cartoon/bosses/robed.gd"
## The Clockmaker of Himself: the same man at three ages ("age" in his card), in
## the same coat, with the same goggles and the same dial on his back.

const DIAL := 23.0
## Height of the hips and of the chest over them, how much he leans, his head,
## and how many hands his clock has.
const AGES := {
	"old": {"hips": 20.0, "chest": 13.0, "lean": 8.0, "head": 10.5, "hands": 2, "tall": 58.0},
	"young": {"hips": 25.0, "chest": 18.0, "lean": 0.0, "head": 10.5, "hands": 3, "tall": 72.0},
	"child": {"hips": 13.0, "chest": 9.0, "lean": 1.0, "head": 12.0, "hands": 1, "tall": 50.0},
}


func body(card: Dictionary) -> Vector2:
	return Vector2(48, AGES[card["age"]]["tall"])


func face(card: Dictionary) -> Vector3:
	return Vector3(0, AGES[card["age"]]["tall"] - 16.0, 38)


func draw(p: CreaturePuppet, pen: PuppetPen, card: Dictionary) -> void:
	var age: String = card["age"]
	var how: Dictionary = AGES[age]
	var t := now(p)
	var push := p._lunge()
	var coat: Color = card["coat"]
	var hips := Vector3(0, how["hips"], -how["lean"] * 0.4) + rock(p)
	var chest := hips + Vector3(0, how["chest"], how["lean"] + push * 6.0)
	pen.contact(Vector2(0, 0.5), Vector2(20, 8.5))
	_dial(pen, Vector3(0, maxf(chest.y + 4.0, DIAL + 3.0), chest.z - 13.0), how["hands"], t, push, card)
	for side: float in [-1.0, 1.0]:
		var turn := p._cycle() + (PI if side > 0.0 else 0.0)
		var foot := Vector3(side * 6.5, 2.8 + (maxf(0.0, cos(turn)) * 4.0 if p.moving else 0.0), 2.0 + (sin(turn) * 7.0 if p.moving else 0.0))
		pen.group(foot, -4.0)
		pen.limb(hips + Vector3(side * 5, -2, 0), (hips + foot) / 2.0 + Vector3(side * 3, 0, 2), foot + Vector3(0, 2, -1), 4.2, 3.6, card["trousers"])
		pen.ball(foot + Vector3(0, 0, 2), Vector3(4.4, 3.0, 6.4), card["shoes"], false)
	pen.group(chest)
	var hem := hips + Vector3(0, -6 if age != "child" else -7.5, -2)
	pen.ball(hem, Vector3(15 if age != "child" else 17, 4.5, 12), coat)
	pen.limb(hem + Vector3(0, 5, 0), hips + Vector3(0, 4, 0), chest, 12.5, 10.0, coat)
	var middle := (hips + chest) / 2.0
	pen.on_surface(middle, Vector3(0, 0, 11), Vector2(6.0, how["chest"] * 0.62), card["waistcoat"])
	for i in 2:
		pen.on_surface(middle, Vector3(0, 2.5 - i * 5.0, 11.4), Vector2(1.2, 1.2), GOLD)
	var head_size: float = how["head"]
	var head := chest + Vector3(0, 8.0 + head_size * 0.75, 2.0 + how["lean"] * 0.6 + push * 2.0)
	match age:
		"old": _old_arms(pen, chest, push, card)
		"young": _young_arms(pen, chest, push, card)
		_: _child_arms(pen, chest, push, t, card)
	_head(p, pen, head, head_size, age, t, card)


## A dial as big as he is. In the last age it has only one hand, and it is stopped.
func _dial(pen: PuppetPen, at: Vector3, hands: int, t: float, push: float, card: Dictionary) -> void:
	pen.group(at, -2.0)
	for i in 4:
		var a := TAU * i / 4.0 + PI / 4.0
		pen.ball(at + Vector3(sin(a), cos(a), 0) * (DIAL + 0.5), Vector3(3.8, 3.8, 2.4), card["brass_dark"], false)
	disc(pen, at, Vector3.BACK, DIAL, 3.2, 3.4, card["brass"], card["paper"])
	var way := signf(pen.depth_of(Vector3.BACK))
	if absf(pen.depth_of(Vector3.BACK)) < 0.2:
		return
	var front := at + Vector3(0, 0, way * 3.4)
	for i in 12:
		var a := TAU * i / 12.0
		var out := Vector3(sin(a), cos(a), 0)
		pen.limb(front + out * 17.8, front + out * 17.0, front + out * (15.6 if i % 3 > 0 else 13.6), 0.7 if i % 3 > 0 else 1.2, 0.7 if i % 3 > 0 else 1.2, PuppetPen.INK, false, false)
	for i in hands:
		var a: float = [0.55, t * 0.5, -t * 1.1][i] * way + push * 1.6 if hands > 1 else 0.0
		var out := Vector3(sin(a), cos(a), 0)
		pen.limb(front, front + out * 8.0, front + out * [12.0, 17.0, 18.0][i], 1.8, 0.8, [PuppetPen.INK, card["hand"], card["coat"]][i], false, false)
	pen.ball(front, Vector3(2.6, 2.6, 1.0), GOLD, false, false)


## The hour hand of some tower, for a stick.
func _hand_of_clock(pen: PuppetPen, from: Vector3, to: Vector3, card: Dictionary) -> void:
	var way := (to - from).normalized()
	pen.limb(from, (from + to) / 2.0, to - way * 9.0, 1.9, 1.9, card["hand"])
	pen.ball(to - way * 12.0, Vector3.ONE * 4.4, card["hand"], false)
	pen.limb(to - way * 9.0, to - way * 7.0, to, 4.2, 0.6, card["hand"], false)


func _old_arms(pen: PuppetPen, chest: Vector3, push: float, card: Dictionary) -> void:
	var hand := chest + Vector3(-14, -6 - push * 4.0, 11 + push * 11.0)
	var way := Vector3(-0.08, 1.0 - maxf(push, 0.0) * 0.7, push).normalized()
	pen.group(hand, 5.0)
	_hand_of_clock(pen, hand - way * minf(26.0, hand.y / maxf(way.y, 0.4)), hand + way * 30.0, card)
	arm(pen, chest + Vector3(-9, 1, 0), hand, Vector3(-4, -4, 0), 4.0, card["coat"], card["skin"], 1.1, 6.0)
	arm(pen, chest + Vector3(9, 1, 0), chest + Vector3(11, -13, 7), Vector3(7, 0, -2), 4.0, card["coat"], card["skin"], 1.1, 2.0)


func _young_arms(pen: PuppetPen, chest: Vector3, push: float, card: Dictionary) -> void:
	for side: float in [-1.0, 1.0]:
		var hand := chest + Vector3(side * (17 - maxf(push, 0.0) * 6.0), -4 - minf(push, 0.0) * 14.0 - maxf(push, 0.0) * 4.0, 7 + push * 12.0)
		var way := Vector3(side * (0.55 - maxf(push, 0.0) * 1.3), 1.0 - maxf(push, 0.0) * 0.6, 0.1 + push * 0.8).normalized()
		pen.group(hand, 5.0)
		_hand_of_clock(pen, hand - way * 9.0, hand + way * (32.0 if side < 0.0 else 22.0), card)
		arm(pen, chest + Vector3(side * 9.5, 2, 0), hand, Vector3(side * 5, -5, 0), 4.4, card["shirt"], card["skin"], 0.9, 6.0)


## He holds a pocket watch as if it were his bear. The sleeves are too long.
func _child_arms(pen: PuppetPen, chest: Vector3, push: float, t: float, card: Dictionary) -> void:
	var watch := chest + Vector3(0, -4 + maxf(push, 0.0) * 13.0 + sin(t * 1.4) * 0.4, 14 + push * 7.0)
	pen.group(watch, 3.0)
	pen.ball(watch + Vector3(0, 10, 0), Vector3(2.6, 2.6, 1.6), card["brass_dark"], false)
	disc(pen, watch, Vector3.BACK, 9.0, 3.0, 2.0, card["brass"], card["paper"])
	if pen.depth_of(Vector3.BACK) > 0.2:
		var front := watch + Vector3(0, 0, 3.4)
		pen.limb(front, front, front + Vector3(0, 5, 0), 0.9, 0.7, PuppetPen.INK, false, false)
		pen.limb(front, front, front + Vector3(3.4, -1.6, 0), 0.9, 0.7, PuppetPen.INK, false, false)
	for side: float in [-1.0, 1.0]:
		var hand := watch + Vector3(side * 8.5, -2, 1)
		arm(pen, chest + Vector3(side * 9, 0, 0), hand, Vector3(side * 5, -4, 0), 4.2, card["coat"], card["coat"], 1.2, 9.0)


func _head(p: CreaturePuppet, pen: PuppetPen, head: Vector3, big: float, age: String, t: float, card: Dictionary) -> void:
	var skin: Color = card["skin"]
	var hair: Color = card["hair"]
	pen.group(head, 7.0)
	match age:
		"old":  # bald on top, and what is missing there is in the beard
			for side: float in [-1.0, 1.0]:
				pen.ball(head + Vector3(side * big * 0.9, -1, -2), Vector3(4.6, 5.0, 5.0), hair)
		"young":
			pen.ball(head + Vector3(0, 2.4, -2), Vector3(big * 1.1, big * 1.02, big), hair)
			pen.limb(head + Vector3(-2, 8, 2), head + Vector3(-7, 17, 2), head + Vector3(6, 17, 1), 5.0, 1.4, hair)
		_:
			pen.ball(head + Vector3(0, 1.6, -2), Vector3(big * 1.08, big * 1.04, big), hair)
			for i in 3:
				var from := head + Vector3((i - 1) * 4.0, big * 0.8, 0)
				pen.limb(from, from + Vector3((i - 1) * 2, 4, 0), from + Vector3((i - 1) * 6 + 2, 6, -1), 3.4, 0.7, hair, false)
	for side: float in [-1.0, 1.0]:
		pen.ball(head + Vector3(side * big * 0.98, -1, 0), Vector3(2.4, 3.0, 2.2), skin, false)
	pen.ball(head + Vector3(0, 0, 1.0), Vector3(big, big * 0.94, big * 0.94), skin, true, false)
	if age == "old" and cos(p._yaw) > -0.5:
		var chin := head + Vector3(0, -big * 0.62, big * 0.55)
		pen.group(chin, 8.0)
		pen.limb(chin, chin + Vector3(0, -8, 6), chin + Vector3(sin(t * 1.5) * 2.0, -23, 3), big * 0.74, 1.2, hair)
		pen.group(head + Vector3(0, 0, 1), 9.0)
		for side: float in [-1.0, 1.0]:
			pen.limb(chin + Vector3(0, 3.6, 5), chin + Vector3(side * 5, 4, 4), chin + Vector3(side * 9, 1.4, 2), 2.6, 0.7, hair, false)
	if age == "young":
		pen.group(head + Vector3(0, 0, 1), 9.0)
		var fringe := head + Vector3(-7, 7, 5)
		pen.limb(fringe, head + Vector3(0, 11, 9), head + Vector3(9, 5, 6), 3.4, 1.6, hair, false)
		line_on(pen, head, Vector3(-3.4, -6.2, 8.2), Vector3(0, -8.0, 8.8), Vector3(4.4, -5.4, 8.0), 0.9)
	if age == "child":
		pen.group(head + Vector3(0, 0, 1), 9.0)
		pen.on_surface(head, Vector3(0, -big * 0.6, big * 0.8), Vector2(2.0, 1.5 + p._bite() * 3.0), Color("7a2a3c"))
		for side: float in [-1.0, 1.0]:  # about to cry
			pen.on_surface(head, Vector3(side * big * 0.55, -big * 0.42, big * 0.75), Vector2(1.5, 2.3), Color("8fd8ff"))
	pen.on_surface(head, Vector3(0, -big * 0.24, big * 1.0), Vector2(1.9, 1.7), skin.darkened(0.14))
	# The goggles do not grow with him: on the child they are huge.
	var lens := {"old": 4.7, "young": 4.5, "child": 5.8}[age] as float
	for side: float in [-1.0, 1.0]:
		var at := Vector3(side * big * 0.46, big * 0.14, big * 0.86)
		pen.on_surface(head, at, Vector2(lens, lens), card["brass"], 0.0, true)
		p.eye(pen, head, at * 1.03, Vector2(lens - 1.3, lens - 1.1))
	brows(pen, head + Vector3(0, big * 0.24, 0), big, {"old": 0.4, "young": 0.9, "child": -1.2}[age], 1.5 if age == "old" else 1.0, hair if age == "old" else PuppetPen.INK)
