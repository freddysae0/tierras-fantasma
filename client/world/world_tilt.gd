class_name WorldTilt
extends RefCounted
## The point of view of the world: neither from above nor from one side. The
## camera squeezes the ground (it is seen at a slant) and what stands on it is
## stretched back, so that a circle on the ground looks like an oval and a tree
## keeps its shape. It is only how it looks: the positions are those of always.

## How tall a tile looks for each pixel it is wide.
const GROUND := 0.8
## The scale of what stands on the ground (characters, trees, houses, names).
const UPRIGHT := Vector2(1.0, 1.0 / GROUND)
## Parallax: how much something leans away from the middle of the screen for
## each pixel it is tall and each pixel it is far. The taller, the more it moves.
const LEAN := 0.00042

const EYE_GLOBAL := &"world_eye"
const LEAN_GLOBAL := &"world_lean"


## What is [param pixels] over the ground, as a distance in the world.
static func up(pixels: float) -> Vector2:
	return Vector2(0.0, -pixels) * UPRIGHT


## Where the camera looks at now, in pixels of the world.
static func look_from(eye: Vector2) -> void:
	RenderingServer.global_shader_parameter_set(EYE_GLOBAL, eye)
