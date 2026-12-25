class_name OverFeet
## How high things go over the feet of a body, in pixels of its drawing. All
## of them are here, so a change of the art or of the camera is made once.

const CHEST := 24.0  # blows and spells land here
const NAME := 54.0  # bottom of the name; creatures with art have their own height
const DAMAGE := 56.0
const WORDS := 60.0  # "evades"…


## That height over the feet of somebody, from its own position: it follows
## the scale of the body. For what is not its child, which has no scale.
static func offset(body: Node2D, height: float) -> Vector2:
	return Vector2(0, -height * body.scale.y)


static func at(body: Node2D, height: float) -> Vector2:
	return body.position + offset(body, height)
