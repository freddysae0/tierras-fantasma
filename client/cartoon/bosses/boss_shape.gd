class_name BossShape
extends RefCounted
## The body of a boss that is like nobody else. CreaturePuppet keeps the time,
## the blow and the fall; this only says what it is made of. Each boss has its
## file in this folder, named after its "shape" in data/bosses_cartoon.json.
##
## draw() runs in other threads: it reads the puppet and writes in the pen,
## nothing else. It cannot keep anything between two poses.


## Width and height of the body, in pixels of its drawing (before "size").
func body(_card: Dictionary) -> Vector2:
	return Vector2(40, 60)


## The face, for the portrait, in pixels of its drawing with y up from the feet:
## the middle in x and y, and the side of the square in z.
func face(card: Dictionary) -> Vector3:
	var all := body(card)
	return Vector3(0, all.y * 0.7, all.x * 0.8)


## How much it turns over when it falls (Puppet.fall_turn).
func fall_turn() -> float:
	return PI * 0.47


func draw(_puppet: CreaturePuppet, _pen: PuppetPen, _card: Dictionary) -> void:
	pass
