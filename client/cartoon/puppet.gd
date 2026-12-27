class_name Puppet
extends Node2D
## Anything alive in the world, drawn by code: it turns smoothly, breathes,
## squashes and stretches. Those who inherit from it say what it is made of
## (build()); this keeps the time, the direction and what is common to all:
## the blow, the hit, the fall and the shadow.

## Drawn at most this many times a second when nothing special happens, and
## when it only stands there.
const WALK_FPS := 30.0
const IDLE_FPS := 12.0
const TURN_SPEED := 14.0
## Never faster than this (radians a second), or half a turn is over in three
## frames and the eye sees a jump and not a turn.
const MOST_TURN := 11.0
## How fast it follows the small changes of the way it goes, per second.
const TRAVEL_RATE := 14.0
const REAL_TURN := 0.8  # cosine: from 37 degrees on it is not a correction
## Less than this left to turn (radians) does not show.
const TURNED := 0.01
## An eye, in halves of its own size: the pupil, its shine and where that is.
const PUPIL := 0.62
const SHINE := 0.22
const SHINE_AT := Vector2(-0.2, -0.2)
## How shut the lid is when nothing happens: wide open, they look frightened.
const LID_AWAKE := 0.62
## Where the upper lid is just before the eye is only a line, and how thick the
## dark edge of the lid is, like lashes.
const LID_LOWEST := 0.4
const LASHES := 0.13
## With a lid of skin, where it ends.
const LID_SHUT := 0.4
## How much the lid goes up with the eyes when they look up.
const LID_FOLLOWS := 0.6
const SPIN_SECONDS := 6.0
## Where the shadow of something [height] tall falls: to the right and down.
const SHADOW_CAST := Vector2(0.62, 0.26)

## For the F3 panel: puppets drawn and microseconds spent since it last looked.
static var drawn := 0
static var spent_usec := 0

## 0 down, 1 left, 2 right, 3 up (protocol order).
var facing := 0
var moving := false
## Pixels walked since it started: they, not the time, move the legs.
var walked := 0.0
## Where it is going now, in pixels of the world: it turns to any direction,
## not only to the four of the protocol.
var travel := Vector2.ZERO
## Turn slowly all the way round (character screens).
var spin := false
var action := UnitAction.new()
## Where its eyes look and when it blinks.
var gaze := Gaze.new()
## Width and height of its drawing, for its name and its portrait.
var body_size := Vector2(28, 50)
## Whether it is what it has to be, or something to fill the gap.
var provisional := false
## How many times bigger than described it is drawn.
var size := 1.0
## Our own character is drawn in every frame.
var every_frame := false

var shadow: PuppetShadow
var _pen := PuppetPen.new()
var _mesh: ArrayMesh
var _time := 0.0
var _yaw := 0.0
## The colour of its eyelids; without one, the lids cut the eye.
var eyelid := Color.TRANSPARENT
var lashes := 0
var waiting := false  # it has asked PuppetStage for a pose
var _until_draw := 0.0
var _seed := randf() * 10.0  # so they do not all breathe and blink together
var _has_eyes := false  # known once it has been drawn
var _speed := 0.0  # pixels per second, smoothed
var _last_walked := 0.0
var _posed_at := -INF  # the time of its last pose


func _init() -> void:
	material = ShaderMaterial.new()
	material.shader = PuppetPen.SHADER


## What it is made of, in the pose of now.
func build(_to: PuppetPen) -> void:
	pass


## Where it looks at when it stands, in radians: 0 towards us, to its right positive.
static func yaw_of(protocol_facing: int) -> float:
	return [0.0, -PI / 2, PI / 2, PI][protocol_facing]


## A card with its colours ("ff8800") ready to use: they are read many times a second.
static func painted(card: Dictionary) -> Dictionary:
	var ready_card := card.duplicate()
	for field: String in card:
		if card[field] is String and card[field].length() == 6 and card[field].is_valid_hex_number():
			ready_card[field] = Color(String(card[field]))
	return ready_card


## Straight to its direction and pose, without turning little by little.
func settle() -> void:
	_yaw = _wanted_yaw()
	_pen.forget()
	_until_draw = 0.0


func _wanted_yaw() -> float:
	var straight := yaw_of(facing)
	if travel == Vector2.ZERO:
		return straight
	var going := atan2(travel.x, travel.y)
	# The server has the last word: a direction that it does not share is old. Its
	# four directions can be up to 67.5 degrees (1.18) away from the real one.
	return going if absf(angle_difference(going, straight)) < 1.3 else straight


## It has gone [param step] pixels in [param delta] seconds. Small changes of way
## come little by little, or each correction would shake it; a real turn at once,
## because the body already takes its time to turn.
func head_for(step: Vector2, delta: float) -> void:
	if step.length_squared() < 0.0001:
		return
	var way := step.normalized()
	if step.length_squared() > 0.06 and travel.dot(way) < REAL_TURN:
		travel = way
	else:
		travel = travel.lerp(way, 1.0 - exp(-TRAVEL_RATE * delta))


## Turns towards where it looks, little by little. Returns whether it is turning.
func _turn(delta: float) -> bool:
	var left := angle_difference(_yaw, _wanted_yaw())
	if absf(left) < TURNED:
		return false
	# From one side to the other, both ways are as long: the one that shows its face.
	if absf(left) > PI - 0.2 and absf(sin(_yaw)) > 0.7:
		left = -absf(left) * signf(sin(_yaw))
	var step := left * (1.0 - exp(-TURN_SPEED * delta))
	_yaw = wrapf(_yaw + clampf(step, -MOST_TURN * delta, MOST_TURN * delta), -PI, PI)
	return true


func _process(delta: float) -> void:
	_time += delta
	action.advance(delta)
	if not moving:
		walked = 0.0
	var pace := maxf(0.0, walked - _last_walked) / maxf(delta, 0.0001)
	_last_walked = walked
	_speed = lerpf(_speed, pace if moving else 0.0, minf(1.0, delta * 10.0))
	var turning := false
	if spin:
		_yaw = fmod(_time / SPIN_SECONDS, 1.0) * TAU
	elif action.kind != UnitAction.Kind.DEATH:
		turning = _turn(delta)
	_until_draw -= delta
	if _has_eyes and action.kind != UnitAction.Kind.DEATH:
		gaze.advance(delta, _yaw, moving or action.is_busy())
		if gaze.is_busy():
			_until_draw = minf(_until_draw, 1.0 / WALK_FPS)
	var lively := every_frame or spin or turning or action.is_busy() or _pen.is_sliding()
	if (_until_draw <= 0.0 or lively) and _in_sight():
		PuppetStage.ask(self)


## One that spins starts its turn again, almost facing us.
func start_turn() -> void:
	_time = -0.6


## How much it needs a new pose: the longer it has waited, the more.
func urgency() -> float:
	if every_frame:
		return INF
	var late := maxf(0.0, -_until_draw) + 0.01
	return late * PuppetStage.BUSY_FIRST if action.is_busy() else late


## The light it gives: its colour, and in the alpha how much (0: none).
func light() -> Color:
	return Color(0, 0, 0, 0)


## How far its light reaches and how high it is, in pixels.
func light_radius() -> float:
	return 130.0


func light_height() -> float:
	return body_size.y * 0.6


## What to show of it in a portrait, in pixels of its drawing.
func face_area() -> Rect2:
	return Rect2(-body_size.x / 2.0, -body_size.y, body_size.x, body_size.y)


## Whether any of it can be on screen: what nobody sees is not worked out.
func _in_sight() -> bool:
	if not is_visible_in_tree():
		return false
	var on_screen := get_global_transform_with_canvas()
	return get_viewport_rect().intersects(on_screen * reach())


## The most it takes up, with its weapon and its longest arm.
func reach() -> Rect2:
	var most := maxf(body_size.x, body_size.y) + 60.0
	return Rect2(-most, -most * 1.2, most * 2.0, most * 1.7)


## Works out how it is now and gives it to the graphics card, without waiting.
func show_pose() -> void:
	var start := Time.get_ticks_usec()
	pose()
	put_pose_on()
	drawn += 1
	spent_usec += Time.get_ticks_usec() - start


## Gives the graphics card the pose that pose() has worked out.
func put_pose_on() -> void:
	if action.kind == UnitAction.Kind.DEATH and not action.is_busy():
		_until_draw = 1.0  # it does not move any more
	else:
		_until_draw = 1.0 / (WALK_FPS if moving or gaze.is_busy() else IDLE_FPS)
	_pen.show_on(material)
	var mesh := PuppetPen.mesh_for(_pen.part_count())
	if mesh != _mesh:
		_mesh = mesh
		RenderingServer.canvas_item_set_custom_rect(get_canvas_item(), true, reach())
		queue_redraw()
	if shadow != null:
		shadow.show_shape(_pen, reach())


## The mesh is always the same: the pose is in the material.
func _draw() -> void:
	if _mesh != null:
		draw_mesh(_mesh, null)


## Works out the pieces of this moment. PuppetStage calls it from other threads:
## it can read and write what is ours, but not touch the scene.
func pose() -> PuppetPen:
	_pen.clear()
	_pen.yaw = _yaw
	_pen.elapsed = _time - _posed_at
	_posed_at = _time
	_pen.tint = action.tint()
	_pen.line = PuppetPen.OUTLINE / sqrt(size)
	_pen.fade = PuppetPen.FADE / size
	build(_pen)
	_pen.finish(Transform2D(0.0, Vector2(size, size), 0.0, Vector2.ZERO) * _whole_body())
	return _pen


## Casts its shadow in the layer of shadows. [param body]: the node whose place
## in the world is ours (this one, or the one that carries it).
func cast_shadow_in(layer: Node, body: Node2D = self) -> void:
	shadow = PuppetShadow.new()
	shadow.owner_node = body
	layer.add_child(shadow)
	material.set_shader_parameter("in_world", true)


## 0 to 1 and back while it breathes.
func breath() -> float:
	return sin((_time + _seed) * 2.6)


## Whether it has its eyes shut now.
func blinking() -> bool:
	_has_eyes = true  # only who has them asks
	return gaze.is_shut()


## Squashed by a hit, or lying on the ground.
func _whole_body() -> Transform2D:
	var hit := action.progress(UnitAction.Kind.HURT)
	if hit >= 0.0:
		var squash := sin(PI * hit) * 0.28
		var shake := sin(hit * TAU * 1.5) * 2.0 * (1.0 - hit)
		return Transform2D(Vector2(1.0 + squash, 0), Vector2(0, 1.0 - squash), Vector2(shake, 0))
	var fall := action.progress(UnitAction.Kind.DEATH)
	if fall < 0.0:
		return Transform2D.IDENTITY
	# It hops, tips over to one side and bounces once.
	var over := 1.0 - pow(1.0 - minf(fall / 0.62, 1.0), 2.0) if fall < 0.62 else 1.0 - 0.1 * sin(PI * (fall - 0.62) / 0.38)
	var side := -1.0 if sin(_yaw) > 0.1 else 1.0
	var flat := 1.0 - 0.14 * minf(fall * 1.5, 1.0)
	var turn := fall_turn() * over
	var lying := Transform2D(side * turn, Vector2.ZERO)
	var body := body_size / size
	# It turns around its feet, so it has to be brought back to the ground.
	var center := Vector2(-side * body.y * 0.42 * sin(turn), -body.x * 0.28 * absf(sin(turn)) - lying_height() * maxf(0.0, -cos(turn)) * flat)
	center.y -= sin(PI * minf(fall / 0.62, 1.0)) * 7.0
	return Transform2D(Vector2(1, 0), Vector2(0, flat), center) * lying


## How much it turns over when it falls: a quarter, on its side.
func fall_turn() -> float:
	return PI * 0.47


## How high its back is over the ground: where it lies when it ends upside down.
func lying_height() -> float:
	return body_size.y / size * 0.8


## 0 (still) to 1 (running): how much the arms swing and the body leans.
func effort() -> float:
	return clampf(_speed / 190.0, 0.0, 1.0)


## Eases that overshoot and settle, like rubber.
static func spring(t: float) -> float:
	return 1.0 - exp(-6.0 * t) * cos(11.0 * t)


## An eye: white with its pupil, which looks where its gaze does, under a lid.
## Only a line when it is shut, and a cross when dead. Its face can say how much
## the lid is [param shut] (0 wide open, 1 shut; blinking shuts the rest) and its
## [param slant] (positive, lower on the right of the screen; 0.5 is a lot).
func eye(pen: PuppetPen, center: Vector3, from: Vector3, size: Vector2, white := Color.WHITE, pupil := PuppetPen.INK,
		shut := LID_AWAKE, slant := 0.0) -> void:
	var front := pen.depth_of(from) / maxf(from.length(), 0.01)
	if front < 0.12:
		return
	var at := pen.project(center + from)
	var wide := size.x * PuppetPen.narrowed(front)
	var line := maxf(0.65, size.x * 0.2)
	if action.kind == UnitAction.Kind.DEATH:
		for way: float in [-0.8, 0.8]:
			pen.flat_limb(at + Vector2(-wide * 0.8, -size.x * way), at, at + Vector2(wide * 0.8, size.x * way), line, line, PuppetPen.INK, false, false)
		return
	var open := minf((1.0 - shut) * (1.0 + gaze.lift * LID_FOLLOWS * shut), 1.0) * gaze.open
	var is_shut := blinking() or open < 0.05 or action.kind == UnitAction.Kind.HURT
	if eyelid.a > 0.0:
		_eye_with_lid(pen, center, from, size, white, pupil, 0.0 if is_shut else open, slant)
		return
	if is_shut:
		var low := at + Vector2(0, size.y * 0.3)
		pen.flat_limb(low - Vector2(wide * 0.9, 0), low + Vector2(0, size.y * 0.4), low + Vector2(wide * 0.9, 0), line, line, PuppetPen.INK, false, false)
		return
	var height := lerpf(LID_LOWEST, -1.0, open)
	var lid := PuppetPen.packed_lid(height, slant)
	var look := gaze.pupil(pen.yaw)
	pen.eye_piece(center, from, size, PuppetPen.INK, Vector2.ZERO, 1.0, PuppetPen.packed_lid(height - LASHES, slant), 0.9)
	pen.eye_piece(center, from, size, white, Vector2.ZERO, 1.0, lid)
	pen.eye_piece(center, from, size, pupil, look, PUPIL, lid)
	var shine := clampf((look.y - height + 0.1) * 4.0, 0.0, 1.0)  # it goes before the lid gets there
	if shine > 0.4:
		pen.eye_piece(center, from, size, Color.WHITE, look + SHINE_AT, SHINE * shine, lid)


## The eye stays whole: a lid of skin comes down over it, with its lashes. They
## point up while it is open and down once it is shut.
func _eye_with_lid(pen: PuppetPen, center: Vector3, from: Vector3, size: Vector2, white: Color, pupil: Color, open: float, slant: float) -> void:
	var whole := PuppetPen.packed_lid(-1.6, 0.0)
	var height := lerpf(LID_SHUT, -1.0, open)
	if height > -1.0:  # the lid, with a soft fold over it
		pen.eye_piece(center, from, size, eyelid.darkened(0.22), Vector2.ZERO, 1.0, whole, 0.45)
		pen.eye_piece(center, from, size, eyelid, Vector2.ZERO, 1.0, whole)
	var front := pen.depth_of(from) / maxf(from.length(), 0.01)
	var wide := size.x * PuppetPen.narrowed(front)
	var at := pen.project(center + from)
	var is_shut := open < 0.12
	if is_shut:
		var corner := Vector2(wide * 0.92, size.y * 0.32)
		pen.flat_limb(at + corner * Vector2(-1, 1), at + Vector2(0, size.y * 0.98), at + corner, 0.75, 0.75, PuppetPen.INK, false, false)
	else:
		var lid := PuppetPen.packed_lid(height, slant)
		var look := gaze.pupil(pen.yaw)
		pen.eye_piece(center, from, size, PuppetPen.INK, Vector2.ZERO, 1.0, PuppetPen.packed_lid(height - LASHES, slant), 0.9)
		pen.eye_piece(center, from, size, white, Vector2.ZERO, 1.0, lid)
		pen.eye_piece(center, from, size, pupil, look, PUPIL, lid)
		var shine := clampf((look.y - height + 0.1) * 4.0, 0.0, 1.0)
		if shine > 0.4:
			pen.eye_piece(center, from, size, Color.WHITE, look + SHINE_AT, SHINE * shine, lid)
	if wide < size.x * 0.45:
		return
	var out := signf(from.x)
	for i in lashes:
		var x := 0.92 - i * 0.3
		var y := lerpf(0.32, 0.65, 1.0 - x * x) if is_shut else minf(_lid_height(height, slant, out * x), sqrt(1.0 - x * x))
		var root := at + Vector2(out * x * wide, y * size.y)
		var tip := root + Vector2(out * lerpf(0.42, 0.62, open) * (1.0 - i * 0.25), lerpf(0.5, -0.5, smoothstep(0.0, 0.3, open))) * size.x * 0.7
		pen.flat_limb(root, (root + tip) / 2.0 + Vector2(0, 0.25), tip, 0.5, 0.25, PuppetPen.INK, false, false)


## Where the edge of a lid is: the same curve as in the shader (eyelids()).
static func _lid_height(height: float, slant: float, x: float) -> float:
	return height + slant * x - lerpf(0.35, -0.2, smoothstep(-0.2, 0.45, height)) * maxf(1.0 - x * x, 0.0)
