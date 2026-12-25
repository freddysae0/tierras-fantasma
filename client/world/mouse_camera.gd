class_name MouseCamera
extends Camera2D
## The camera of the world: it hangs from our character and leans a little
## towards the mouse, to see further where we are looking. Over a window of the
## game it stays where it is; when the mouse leaves the screen it comes back.

## How far it goes with the mouse at the edge of the screen, in pixels of the world.
const REACH := Vector2(120, 90)
## Around the middle (0 to 1) it does not move: we are aiming at something near.
const STILL := 0.12
## How much of the way it goes in a second (the bigger, the stiffer).
const STIFFNESS := 4.5

var _pointer := Vector2.ZERO  # from -1 to 1, 0 in the middle
var _inside := false


func _init() -> void:
	name = "Camera"
	zoom = Vector2(1.0, WorldTilt.GROUND)
	position_smoothing_enabled = false


func _input(event: InputEvent) -> void:
	if event is InputEventMouseMotion:
		point_at((event as InputEventMouseMotion).position)


func _notification(what: int) -> void:
	if what == NOTIFICATION_WM_MOUSE_EXIT or what == NOTIFICATION_WM_WINDOW_FOCUS_OUT:
		_inside = false


## [param on_screen]: where the mouse is, in pixels of the screen.
func point_at(on_screen: Vector2) -> void:
	_inside = true
	if get_viewport().gui_get_hovered_control() == null:
		var half := get_viewport_rect().size / 2.0
		_pointer = ((on_screen - half) / half).clamp(-Vector2.ONE, Vector2.ONE)


## Where it wants to be, from our character.
func wanted() -> Vector2:
	var far := _pointer.length()
	if not _inside or far <= STILL:
		return Vector2.ZERO
	return _pointer / far * minf((far - STILL) / (1.0 - STILL), 1.0) * REACH


## The point of the world in the middle of the screen. [param delta] later.
func advance(delta: float) -> Vector2:
	offset = offset.lerp(wanted(), 1.0 - exp(-STIFFNESS * delta))
	var body := get_parent() as Node2D
	return (body.position if body != null else Vector2.ZERO) + offset
