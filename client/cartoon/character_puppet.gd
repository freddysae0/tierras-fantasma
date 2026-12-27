class_name CharacterPuppet
extends Puppet
## A person: players, NPCs and the creatures with the body of one. A bean with
## a big head, rubber arms and round hands. What each race, class and trade
## looks like is in data/characters_cartoon.json.

const DATA_PATH := "res://data/characters_cartoon.json"
const STRIDE := 46.0  # pixels in two steps
## Where things are, before the race makes it taller or wider.
const HIP := 12.0
const CHEST := 20.0
const SHOULDER := 24.5  # of the body: where the neck starts
## Where an arm comes out: at the side of the belly and well under the chin,
## or it would cross the chest and look like a cheek.
const ARM := Vector3(9.6, 20.6, 0.0)
const ARM_WIDTH := 2.9
const NECK := 11.5  # from the shoulders to the middle of the head
const HEAD := SHOULDER + NECK
const HEAD_SIZE := Vector3(11.5, 10.5, 10.5)
const HAND := 3.4
const HAIR_AT := Vector3(0, 2.0, -3.4)  # from the middle of the head
## How near us a part of an arm has to be to go over the body.
const NEARER := 4.0
const BLADE := {"sword": 19.0, "dagger": 10.0, "hammer": 17.0, "mace": 15.0, "staff": 20.0, "spear": 24.0, "bow": 13.0, "": 0.0}
const WOOD := Color("8a5a34")
const STEEL := Color("e3e9f4")

static var _data := {}

var race_id := 1
var appearance := {}
var _race := {}
var _wear := {}
var _skin := Color.WHITE
var _hair := Color.WHITE
var _tall := 1.0
var _wide := 1.0
## What it does now and then while it only stands; off, it just breathes.
var gestures_on := true
var _gesture := IdleGesture.new(_seed)
var _resting: IdleGesture.Pose  # how it moves the body in this pose; null, not at all


static func data() -> Dictionary:
	if _data.is_empty():
		_data = JSON.parse_string(FileAccess.get_file_as_string(DATA_PATH))
	return _data


## [param look]: the fields of the character (skin_tone, hair_style…, class_id)
## or, with "outfit", the clothes of a trade.
func setup(race: int, look: Dictionary) -> void:
	race_id = race
	appearance = look.duplicate()
	_race = data()["races"].get(str(race), data()["races"]["1"])
	var outfits: Dictionary = data()["outfits"]
	var classes: Dictionary = data()["classes"]
	_wear = outfits[look["outfit"]] if outfits.has(look.get("outfit", "")) else classes.get(str(int(look.get("class_id", 0))), classes["0"])
	_wear = painted(_wear)
	_skin = Color(String(look["skin"])) if look.has("skin") else _pick(_race["skin"], look.get("skin_tone", 0))
	_hair = _pick(data()["hair"], look.get("hair_color", 0))
	_tall = _race.get("tall", 1.0)
	_wide = _race.get("wide", 1.0) * (0.92 if int(look.get("body_type", 0)) == 1 else 1.0)
	_gesture.holds = [_wear.get("offhand", ""), _wear.get("weapon", "")]
	_gesture.tall_hat = _wear.get("hat", "") in ["pointy", "antlers", "halo", "cap"]
	body_size = Vector2(28.0 * _wide, SHOULDER * _tall + (NECK + 14.0) * _race.get("head", 1.0))
	settle()


static func _pick(colours: Array, option: Variant) -> Color:
	return Color(String(colours[int(option) % colours.size()]))


## Until setup() says who it is, there is nothing to draw.
func _in_sight() -> bool:
	return _is_somebody() and super()


func _is_somebody() -> bool:
	return not _wear.is_empty()


## The names of the gestures that it can do with what it holds.
func gestures() -> Array[String]:
	return _gesture.names()


## Does the gesture [param what] now. Returns false if it cannot: it does not go
## with its weapon, or it is not just standing there.
func do_gesture(what: String) -> bool:
	return _is_resting() and _gesture.play(what, _yaw)


## The gesture of now; empty while it only breathes.
func gesture() -> String:
	return _gesture.current


## From 0 to 1, for its face: how much a gesture opens its mouth and shuts its eyes.
func mouth_open() -> float:
	return _resting.mouth_open if _resting != null else 0.0


func eyes_shut() -> float:
	return clampf(_resting.eyes_shut, 0.0, 1.0) if _resting != null else 0.0


func _is_resting() -> bool:
	return (gestures_on and not spin and not moving and action.kind == UnitAction.Kind.NONE and not _wear.is_empty()
			and absf(angle_difference(_yaw, _wanted_yaw())) < TURNED)


func _process(delta: float) -> void:
	super(delta)
	_gesture.advance(delta, _is_resting(), _yaw)
	if _gesture.is_moving():
		_until_draw = minf(_until_draw, 1.0 / WALK_FPS)


## The pose of an arm: where the hand is, how its elbow bends, where the
## weapon points and how thick the arm is (longer, thinner).
class Arm:
	var hand := Vector3.ZERO
	var elbow := Vector3.ZERO
	var points_to := Vector3.UP
	var longer := 1.0


## Length of an arm that hangs, to compare with one that hits.
func arm_rest() -> float:
	return shoulder(1.0).distance_to(Vector3(14.6 * _wide, 10.6 * _tall, 1.0))


## The magic in its hands; without it, the gem of a staff.
func light() -> Color:
	var color: Color = _wear.get("gem", _wear.get("trim", Color.WHITE))
	var lift := action.cast_lift()
	if lift > 0.0:
		return Color(color, lift)
	if _wear.get("weapon", "") == "staff" and action.kind != UnitAction.Kind.DEATH:
		return Color(color, 0.3)
	return super()


func face_area() -> Rect2:
	var big: float = _race.get("head", 1.0)
	var side := 32.0 * big * size
	return Rect2(-side / 2.0, -(SHOULDER * _tall + NECK * big) * size - side * 0.52, side, side)


func shoulder(side: float) -> Vector3:
	return Vector3(side * ARM.x * _wide, ARM.y * _tall, 0.0)


func build(pen: PuppetPen) -> void:
	var step := walked / STRIDE * TAU
	var going := effort()
	var swing := sin(step) if moving else 0.0
	var bob := absf(cos(step)) * (1.2 + going * 1.6) if moving else breath() * 0.45
	var squash := 1.0 + (0.05 * cos(step * 2.0) * (0.5 + going) if moving else breath() * 0.018)
	var lean := Vector3(0, 0, 2.6 * going)
	var blow := action.progress(UnitAction.Kind.ATTACK)
	var lift := action.cast_lift()
	var twist := 0.0
	if blow >= 0.0:
		var push := _blow_push(blow)
		lean.z += push * 5.0
		squash *= 1.0 - 0.1 * (1.0 if push < 0.0 else -0.6) * absf(push)
		twist = push * 0.45
	if lift > 0.0:
		squash *= 1.0 + 0.06 * lift
		bob += lift * 1.6
	var standing := _trunk(squash, twist, lean, Vector3(0, bob, 0))
	var trunk := standing
	_resting = _gesture.pose()
	var hop := 0.0
	if _resting != null:
		hop = _resting.hop
		trunk = _trunk(squash * (1.0 + _resting.stretch), twist + _resting.twist, lean + _resting.lean,
				Vector3(0, bob - _resting.drop * _tall, 0) + _resting.sway)
	pen.contact(Vector2(0, 0.5), Vector2(15.0 * _wide, 6.5) * (1.0 - hop * 0.03))
	pen.place(Transform3D(Basis.IDENTITY, Vector3(0, hop, 0)))
	var up := func(v: Vector3) -> Vector3:  # the whole upper body moves together
		return trunk * v
	_draw_legs(pen, step, going, up)
	_draw_cape(pen, swing, going, up)
	_draw_body(pen, up)
	var neck := _head_place(trunk)
	pen.place(Transform3D(Basis.IDENTITY, Vector3(0, hop, 0)) * neck)
	var straight := _yaw
	_yaw += atan2(neck.basis.z.x, neck.basis.z.z)  # the head decides what it shows by where it looks
	_draw_head(pen, up, blow, lift)
	_yaw = straight
	pen.place(Transform3D(Basis.IDENTITY, Vector3(0, hop, 0)))
	var strong := _strong_arm(blow, lift, swing, going)
	var weak := _weak_arm(blow, lift, swing, going)
	if _resting != null:
		_gesture_arm(pen, 1.0, strong, standing, trunk, neck)
		_gesture_arm(pen, -1.0, weak, standing, trunk, neck)
	_draw_arm(pen, 1.0, strong, up, _wear.get("weapon", ""), blow)
	_draw_arm(pen, -1.0, weak, up, _wear.get("offhand", ""), -1.0)
	if blow >= 0.0:
		_draw_trail(pen, blow, up)
	if lift > 0.05:
		_draw_magic(pen, strong, weak, lift, up)


## Where each point of the upper body goes: squashed, twisted, and leaning more
## the higher it is.
func _trunk(squash: float, twist: float, lean: Vector3, at: Vector3) -> Transform3D:
	var thin := _wide / sqrt(squash)
	return Transform3D(Vector3(cos(twist) * thin, 0, -sin(twist)), Vector3(0, _tall * squash, 0) + lean / HEAD,
			Vector3(sin(twist) * thin, 0, cos(twist)), at)


## How a gesture moves the head: it turns, nods and tilts on the neck.
func _head_place(trunk: Transform3D) -> Transform3D:
	if _resting == null:
		return Transform3D.IDENTITY
	var root := trunk * Vector3(0, SHOULDER, 1.0)
	var turned := Basis(Vector3.UP, _resting.head.y) * Basis(Vector3.RIGHT, _resting.head.x) * Basis(Vector3.BACK, _resting.head.z)
	return Transform3D(turned, root + _resting.neck) * Transform3D(Basis.IDENTITY, -root)


## Takes an arm from its pose to where the gesture wants it. A staff stays where
## it stands on the ground, whatever the body does.
func _gesture_arm(pen: PuppetPen, side: float, arm: Arm, standing: Transform3D, trunk: Transform3D, neck: Transform3D) -> void:
	var to := _resting.hands[1 if side > 0.0 else 0]
	# The arm is drawn a little higher or lower than it is.
	var root := Vector3(side * ARM.x, ARM.y, 0)
	var lift := _near_lift(pen, trunk * root)
	if _wear.get("weapon" if side > 0.0 else "offhand", "") in ["staff", "spear"]:
		arm.hand = trunk.affine_inverse() * (standing * arm.hand + _near_lift(pen, standing * root) - lift)
	if to.share == 0.0:
		return
	var at := to.at
	if to.on_head:
		var big: float = _race.get("head", 1.0)
		var center := trunk * Vector3(0, SHOULDER, 1.0) + Vector3(0, NECK * big, 0)
		at = trunk.affine_inverse() * (neck * (center + to.at * HEAD_SIZE * big) - lift)
	arm.hand = arm.hand.lerp(at, to.share)
	arm.elbow = arm.elbow.lerp(to.elbow, to.share)
	if to.points_to != Vector3.ZERO:
		arm.points_to = arm.points_to.lerp(to.points_to, to.share)


## -1 pulled back, 1 thrown forward, over a blow.
static func _blow_push(t: float) -> float:
	if t < 0.3:
		return -sin(t / 0.3 * PI / 2)
	if t < 0.48:
		return lerpf(-1.0, 1.0, smoothstep(0.3, 0.48, t))
	return 1.0 - spring((t - 0.48) / 0.52)


# --- The parts --------------------------------------------------------------------

## How a band round the body bends: 1 seen from the front, -1 from behind, and
## in between on its way.
func _round_the_front() -> float:
	return clampf((cos(_yaw) + 0.25) * 2.5, -1.0, 1.0)


func _draw_legs(pen: PuppetPen, step: float, going: float, up: Callable) -> void:
	var trousers: Color = _wear["legs"]
	var boots: Color = _wear["feet"]
	pen.group(Vector3.ZERO, -3.0)
	for side: float in [-1.0, 1.0]:
		var phase := step + (0.0 if side > 0.0 else PI)
		var ahead := sin(phase) * (5.5 + going * 3.5) if moving else 0.0
		var raised := maxf(0.0, cos(phase)) * (3.0 + going * 3.5) if moving else 0.0
		var foot := Vector3(side * 5.0 * _wide, 2.6 + raised, ahead + 0.8)
		var knee := Vector3(0, 0, 2.0 + raised * 0.6)
		if _resting != null:
			foot += _resting.feet[1 if side > 0.0 else 0]
			knee.x = side * _resting.knees
		var hip: Vector3 = up.call(Vector3(side * 4.4, HIP, 0))
		if not _wear.get("robe", false):
			pen.limb(hip, (hip + foot) / 2 + knee, foot + Vector3(0, 1.2, -0.8), 4.0 * _wide, 3.4, trousers)
		pen.ball(foot + Vector3(0, 0, 0.8), Vector3(4.0, 2.9, 5.2), boots)


func _draw_cape(pen: PuppetPen, swing: float, going: float, up: Callable) -> void:
	if not _wear.has("cape"):
		return
	# From behind it is over everything; if not, even the legs are over it.
	pen.group(Vector3.ZERO, 6.0 if cos(_yaw) < -0.15 else -9.0)
	var fly := 3.0 + going * 9.0 + breath() * 0.8
	var top: Vector3 = up.call(Vector3(0, SHOULDER + 2.0, -5))
	var end: Vector3 = up.call(Vector3(swing * 2.0, 13.5 + going * 4.0, -5.0 - fly))
	pen.limb(top, (top + end) / 2 + Vector3(0, 1, -3), end, 8.0 * _wide, 10.5 * _wide, _wear["cape"])


func _draw_body(pen: PuppetPen, up: Callable) -> void:
	var cloth: Color = _wear["torso"]
	var trim: Color = _wear["trim"]
	pen.group(Vector3.ZERO)
	pen.is_the_body()
	if _wear.get("robe", false):
		# Straight down: on a short body, or one that squats, any other bend would fold it.
		var top: Vector3 = up.call(Vector3(0, CHEST + 2, 0))
		var hem := Vector3(0, minf(9.6, top.y - 0.5), 0)
		pen.limb(top, (top + hem) / 2.0, hem, 8.6 * _wide, 10.2 * _wide, cloth)
	var belly: Vector3 = up.call(Vector3(0, CHEST - 1.5, 0))
	pen.ball(belly, Vector3(9.8 * _wide, 10.6 * _tall, 8.4 * _wide), cloth)
	if _wear.has("apron"):
		pen.on_surface(belly, Vector3(0, -1.5, 8.0), Vector2(6.8 * _wide, 8.2 * _tall), _wear["apron"])
	else:
		# The belt goes all the way round: a low, wide smile from the front.
		var left: Vector3 = up.call(Vector3(0, CHEST - 5.5, 0))
		var half := pen.flat_radii(Vector3(8.7 * _wide, 1, 7.4 * _wide)).x
		var at := pen.project(left)
		pen.flat_limb(at + Vector2(-half, -0.5), at + Vector2(0, 4.4 * _round_the_front()), at + Vector2(half, -0.5), 1.3, 1.3, trim, false, false)
		pen.on_surface(left, Vector3(0, -1.2, 8.4 * _wide), Vector2(2.2, 2.0), trim.lightened(0.35), 0.0, true)
	if _wear.has("shoulders"):
		var plates: Color = _wear["shoulders"]
		for side: float in [-1.0, 1.0]:
			var at: Vector3 = up.call(Vector3(side * (ARM.x + 0.8), ARM.y - 0.4, 0))
			at += _near_lift(pen, at)
			pen.group(at, 8.0 if pen.depth_of(at) > 3.0 else -2.5)
			pen.ball(at, Vector3(4.0, 3.3, 4.0), plates)


func _draw_head(pen: PuppetPen, up: Callable, blow: float, lift: float) -> void:
	var big: float = _race.get("head", 1.0)
	# The head comes a little late, like something loose on a spring.
	var late := Vector3(0, 0, -_blow_push(blow) * 1.6 if blow >= 0.0 else 0.0)
	# Heads are all about the same size: on a short body it still goes over the shoulders.
	var center: Vector3 = up.call(Vector3(0, SHOULDER, 1.0)) + Vector3(0, NECK * big, 0) + late
	var size := HEAD_SIZE * big
	var hat: String = _wear.get("hat", "")
	pen.group(Vector3(0, 0, 0.5), 0.5)
	# Hair and beard are drawn twice, under the head and over it: the one over it
	# grows as that side turns towards us, so nothing comes or goes at once.
	_draw_hair_back(pen, center, size, hat)
	if cos(_yaw) < 0.05:
		_draw_beard(pen, center, size)
	_draw_ears(pen, center, size)
	if hat in ["hood", "helmet"]:
		# The shell goes over the head and leaves the face in the open.
		pen.ball(center + Vector3(0, 1.0, -0.8), size + Vector3(2.4, 2.4, 2.0), _wear["hat_color"])
		pen.on_surface(center, Vector3(0, -1.2, size.z * 0.84), Vector2(size.x * 0.86, size.y * 0.8), _skin, 0.0, true)
	else:
		pen.ball(center, size, _skin)
		# The hair on the side of the head, which from behind covers it all.
		var sideways := smoothstep(0.55, 0.95, absf(sin(_yaw))) if cos(_yaw) > 0.0 else 1.0
		if sideways > 0.0 and int(appearance.get("hair_style", 0)) != 1:
			var back := smoothstep(0.0, 0.5, -cos(_yaw))
			pen.ball(center + Vector3(0, 3.4, -5.0).lerp(HAIR_AT, back), (Vector3(size.x, size.y * 0.86, size.z * 0.72) * sideways).lerp(_hair_size(size), back), _hair, back > 0.5, false)
	_draw_hair_back(pen, center, size, hat, smoothstep(0.0, 0.6, -cos(_yaw)))
	_draw_fringe(pen, center, size, hat)
	_draw_face(pen, center, size, blow, lift)
	_draw_hat(pen, center, size, hat)


func _draw_ears(pen: PuppetPen, center: Vector3, size: Vector3) -> void:
	var kind: String = _race.get("ears", "")
	for side: float in [-1.0, 1.0]:
		var root := center + Vector3(side * size.x * 0.88, 0.5, -0.5)
		match kind:
			"long": pen.limb(root, root + Vector3(side * 4, 1.5, -1), root + Vector3(side * 8.5, 5.5, -2.5), 2.7, 0.5, _skin)
			"wing": pen.limb(root, root + Vector3(side * 6, 0.5, -1), root + Vector3(side * 12, 3.0, -2.0), 3.8, 0.5, _skin)
			"short": pen.limb(root, root + Vector3(side * 2, 1, 0), root + Vector3(side * 4.5, 2.8, -1), 2.6, 0.6, _skin)
			"round": pen.ball(root + Vector3(side * 0.8, 1.2, 0), Vector3(2.4, 3.2, 1.6), _skin)
			_: pen.ball(root, Vector3(2.0, 2.6, 2.0), _skin)


func _draw_face(pen: PuppetPen, center: Vector3, size: Vector3, blow: float, lift: float) -> void:
	var hollow: bool = _race.get("hollow", false)
	var white := Color("fff3a0") if hollow else Color.WHITE
	_draw_beard(pen, center, size, smoothstep(-0.35, 0.05, cos(_yaw)))
	for side: float in [-1.0, 1.0]:
		var at := Vector3(side * size.x * 0.4, 0.4, size.z * 0.86)
		if hollow:
			pen.on_surface(center, at, Vector2(4.0, 4.6), _skin.darkened(0.45))
		eye(pen, center, at, Vector2(2.9, 3.9) * (0.8 if hollow else 1.0), white)
		if blow >= 0.0 and blow < 0.7:  # frowning
			var brow := pen.project(center + at + Vector3(0, 4.6, 0.6))
			var seen := pen.shows(at, 1.0, 5.0)
			if seen > 0.0:
				pen.flat_limb(brow + Vector2(-side * 3.2, 2.0) * seen, brow, brow + Vector2(side * 3.2, -1.0) * seen, seen, seen, PuppetPen.INK, false, false)
	var nose: float = _race.get("nose", 0.0)
	if nose > 0.0:
		pen.on_surface(center, Vector3(0, -2.4, size.z * 1.02), Vector2(1.9, 1.6) * nose, _skin.lerp(Color("e05a4a"), 0.28), 0.0, true)
	var mouth := Vector3(0, -5.6, size.z * 0.8)
	var mouth_seen := pen.shows(mouth, 1.0, 4.5)
	if mouth_seen > 0.0:
		var open := 0.0
		if blow >= 0.25 and blow < 0.75:
			open = 1.0
		elif lift > 0.4:
			open = 0.7
		elif action.kind == UnitAction.Kind.HURT:
			open = 0.8
		if open > 0.0:
			pen.on_surface(center, mouth, Vector2(2.6, 2.4 * open), Color("6a1f2c"), 0.0, true)
		elif int(appearance.get("beard", 0)) == 0:
			var at := pen.project(center + mouth)
			pen.flat_limb(at + Vector2(-2.0, -0.4) * mouth_seen, at + Vector2(0, 1.4), at + Vector2(2.0, -0.4) * mouth_seen, 0.55 * mouth_seen, 0.55 * mouth_seen, PuppetPen.INK, false, false)
	if _race.get("tusks", false):
		for side: float in [-1.0, 1.0]:
			var root := Vector3(side * 4.2, -7.6, size.z * 0.8)
			var seen := pen.shows(root, 0.0, 4.0)
			if seen > 0.0:
				var at := center + root
				pen.limb(at, at + Vector3(side * 0.8, 1.5, 1), at + Vector3(side * 0.6, 3.0, 1), 1.9 * seen, 1.3 * seen, PuppetPen.INK, false, false)
				pen.limb(at, at + Vector3(side * 0.8, 1.5, 1), at + Vector3(side * 0.6, 3.0, 1), 1.1 * seen, 0.5 * seen, Color("fff6dc"), false, false)


## [param over]: under the head if it is negative; if not, how much of it is over it.
func _draw_beard(pen: PuppetPen, center: Vector3, size: Vector3, over := -1.0) -> void:
	var style := int(appearance.get("beard", 0))
	if style == 0 or over == 0.0:
		return
	var share := absf(over)
	var long: float = _race.get("beard", 1.0) * [0.0, 0.6, 1.0, 1.5][mini(style, 3)]
	var chin := center + Vector3(0, -7.6, size.z * 0.55)
	pen.limb(chin, chin + Vector3(0, -3.0 * long, 1.5), chin + Vector3(0, -7.0 * long, 1.0), 6.2 * share, 2.2 * share, _hair, true, over < 0.0 or over == 1.0)
	if over < 0.0:
		return
	for side: float in [-1.0, 1.0]:  # moustache
		var at := center + Vector3(side * 0.6, -4.2, size.z * 0.98)
		var seen := pen.shows(at - center, 0.0, 4.0)
		if seen > 0.0:
			pen.limb(at, at + Vector3(side * 2.4, 0.3, 0), at + Vector3(side * 5.0, -1.6, -1.6), 1.8 * seen, 0.8 * seen, _hair, false, false)


func _hair_size(head: Vector3) -> Vector3:
	return Vector3(head.x + 1.5, head.y + 0.6, head.z * 0.84)


## Hair styles: 0 short, 1 bald on top, 2 long, 3 bun, 4 tufts, 5 plait.
## [param over]: under the head if it is negative; if not, how much of it is over it.
func _draw_hair_back(pen: PuppetPen, center: Vector3, size: Vector3, hat: String, over := -1.0) -> void:
	var style := int(appearance.get("hair_style", 0))
	if hat in ["hood", "helmet"] or over == 0.0:
		return
	var share := absf(over)
	var line := over < 0.0  # the one under the head gives the outline of both
	if style == 1:
		pen.ball(center + Vector3(0, -1.0, -3.0), Vector3(size.x + 0.8, size.y * 0.62, size.z * 0.8) * share, _hair, true, line)
		return
	if line:  # the one over the head is in _draw_head
		pen.ball(center + HAIR_AT, _hair_size(size), _hair)
	match style:
		2: pen.limb(center + Vector3(0, 0, -4), center + Vector3(0, -8, -8), center + Vector3(0, -14, -7), 11.0 * share, 7.5 * share, _hair, true, line)
		3: pen.ball(center + Vector3(0, size.y + 3.5, -3), Vector3(4.8, 4.4, 4.8) * share, _hair, true, line)
		4:
			for i in 5:
				var a := lerpf(-1.1, 1.1, i / 4.0)
				var root := center + Vector3(sin(a) * size.x * 0.8, cos(a) * size.y * 0.8 + 1.0, -1.5)
				pen.limb(root, root + Vector3(sin(a) * 3, cos(a) * 3, -1), root + Vector3(sin(a) * 7, cos(a) * 6 + 1.0, -3), 3.4 * share, 0.6 * share, _hair, true, line)
		5: pen.limb(center + Vector3(0, -2, -10), center + Vector3(3, -10, -13), center + Vector3(1, -19, -10), 4.0 * share, 2.2 * share, _hair, true, line)


func _draw_fringe(pen: PuppetPen, center: Vector3, size: Vector3, hat: String) -> void:
	var style := int(appearance.get("hair_style", 0))
	if style == 1 or hat in ["hood", "helmet", "bandana"]:
		return
	# A cap down to the eyebrows, and the locks that hang from it.
	pen.ball(center + Vector3(0, 7.4, 0.2), Vector3(size.x * 0.9, 3.4, size.z * 0.86), _hair, false, false)
	for lock: Vector2 in ([Vector2(-5.6, 4.4), Vector2(0.6, 5.0), Vector2(6.0, 4.0)] if style != 2 else [Vector2(-6.4, 5.0), Vector2(6.4, 5.0)]):
		var from := Vector3(lock.x, 5.6, size.z * 0.66)
		var seen := pen.shows(from, 0.0, 5.0)
		if seen > 0.0:
			pen.ball(center + from, Vector3(lock.y, 3.0, 2.6) * seen, _hair, false, false)


func _draw_hat(pen: PuppetPen, center: Vector3, size: Vector3, hat: String) -> void:
	if hat == "":
		return
	var color: Color = _wear["hat_color"]
	var top := center + Vector3(0, size.y * 0.62, -0.5)
	match hat:
		"pointy":
			pen.group(Vector3(0, 0, 1), 1.0)
			pen.ball(top + Vector3(0, -0.5, 0), Vector3(size.x + 5.5, 1.6, size.z + 4.5), color)
			var sway := breath() * 1.0 - effort() * 4.0
			pen.limb(top + Vector3(0, 1.0, 0), top + Vector3(0, 12, sway - 1.0), top + Vector3(3.5, 19, sway * 2.0 - 5.0), size.x * 0.82, 1.2, color)
			var band := pen.project(top + Vector3(0, 1.8, 0))
			pen.flat_limb(band + Vector2(-9, 0.5), band + Vector2(0, 4.5), band + Vector2(9, 0.5), 1.4, 1.4, _wear["trim"], false, false)
		"hood":  # the shell is already on (_draw_head): only its point
			pen.limb(center + Vector3(0, size.y * 0.9, -3), center + Vector3(0, size.y + 6, -5), center + Vector3(0, size.y + 5, -12), 5.0, 1.0, color)
		"helmet":  # and here, its crest
			pen.group(Vector3(0, 0, 1), 1.0)
			for i in 6:
				var a := lerpf(0.5, -1.25, i / 5.0)
				pen.ball(center + Vector3(0, cos(a) * (size.y + 4.2), sin(a) * (size.z + 3.0)), Vector3(2.0, 3.0, 3.4), Color("d8433f"), false)
		"bandana":
			pen.ball(center + Vector3(0, 5.0, -1.0), Vector3(size.x + 1.0, size.y * 0.62, size.z + 0.4), color)
			var knot := center + Vector3(0, 2.5, -size.z - 1.0)
			for side: float in [-1.0, 1.0]:
				pen.limb(knot, knot + Vector3(side * 2, -1, -3), knot + Vector3(side * 4, -4 + breath(), -5 - effort() * 4), 1.8, 1.2, color)
		"headband":
			var at := pen.project(center + Vector3(0, 4.2, 0))
			var half := size.x * 0.97
			pen.flat_limb(at + Vector2(-half, 0), at + Vector2(0, 4.0 * _round_the_front()), at + Vector2(half, 0), 1.6, 1.6, color, false, false)
			var knot := center + Vector3(0, 3.5, -size.z)
			pen.limb(knot, knot + Vector3(2, -1, -4), knot + Vector3(3, -5 + breath(), -7 - effort() * 5), 1.4, 1.0, color)
		"feather":
			var at := pen.project(center + Vector3(0, 5.0, 0))
			var half := size.x * 0.98
			pen.flat_limb(at + Vector2(-half, 0), at + Vector2(0, 4.0 * _round_the_front()), at + Vector2(half, 0), 1.5, 1.5, color, false, false)
			var root := center + Vector3(8.5, 4.5, -5)
			var blade: Color = _wear["trim"].lightened(0.25)
			var middle := root + Vector3(3.0, 5.5, -4.5 - effort())
			var end := root + Vector3(3.5, 12.0, -11.0 - effort() * 4)
			pen.limb(root, (root + middle) / 2, middle, 0.8, 2.8, blade)
			pen.limb(middle, (middle + end) / 2 + Vector3(0.6, 0.8, 0), end, 2.8, 0.5, blade)
			pen.limb(root, middle, end, 0.5, 0.3, blade.darkened(0.45), false, false)
		"cap":
			pen.ball(top + Vector3(0, 2.5, -0.5), Vector3(size.x * 0.86, 4.6, size.z * 0.84), color)
			pen.ball(top + Vector3(0, 0.0, 0), Vector3(size.x + 1.5, 1.8, size.z + 1.5), _wear["trim"])
		"antlers":
			for side: float in [-1.0, 1.0]:
				var root := center + Vector3(side * 6.0, size.y * 0.82, -1)
				pen.limb(root, root + Vector3(side * 5, 4, 0), root + Vector3(side * 6, 12, -1), 1.9, 0.9, color)
				pen.limb(root + Vector3(side * 3.6, 4.5, 0), root + Vector3(side * 7, 5, 0), root + Vector3(side * 10, 9, 0), 1.4, 0.7, color)
		"halo":
			var at := center + Vector3(0, size.y + 6.0 + breath(), 0)
			pen.ball(at, Vector3(8.5, 1.2, 8.5), color, false)
			pen.ball(at + Vector3(0, 0.2, 0), Vector3(5.6, 0.4, 5.6), Color("e6f4ff"), false, false)


# --- The arms -----------------------------------------------------------------------

func _strong_arm(blow: float, lift: float, swing: float, going: float) -> Arm:
	var arm := _loose_arm(1.0, -swing, going)
	arm.points_to = Vector3(0.6, 0.85, 0.25 + going * 0.3)
	if _wear.get("weapon", "") in ["staff", "spear"]:
		arm.points_to = Vector3(0.05, 1.0, 0.1)
	if blow >= 0.0:
		_strike(arm, blow)
	elif lift > 0.0:
		_raise(arm, 1.0, lift)
	return arm


func _weak_arm(blow: float, lift: float, swing: float, going: float) -> Arm:
	var arm := _loose_arm(-1.0, swing, going)
	arm.points_to = Vector3(-0.2, 0.7, 0.8)
	if blow >= 0.0:
		# The other one goes the opposite way, to keep the balance.
		var push := _blow_push(blow)
		arm.hand += Vector3(-3.0 * absf(push), 4.0 * absf(push), -8.0 * push)
	elif lift > 0.0:
		_raise(arm, -1.0, lift)
	return arm


func _loose_arm(side: float, swing: float, going: float) -> Arm:
	var arm := Arm.new()
	arm.hand = Vector3(side * (14.6 + going * 1.0), 10.6 + absf(swing) * (2.0 + 4.0 * going) + breath() * 0.4, 1.0 + swing * (6.5 + 7.0 * going))
	arm.elbow = Vector3(side * 14.8, 16.8, -1.5 + swing * 3.0)
	return arm


## A blow: pulls the arm back like a spring, throws it round far longer than
## it is, and lets it come back shaking.
func _strike(arm: Arm, t: float) -> void:
	var rest := arm.hand
	if _wear.get("weapon", "") == "bow":
		var pull := clampf(t / 0.45, 0.0, 1.0) if t < 0.5 else 1.0 - spring((t - 0.5) / 0.5)
		arm.hand = rest.lerp(Vector3(5.0, 25.0, 19.0), clampf(t / 0.15, 0.0, 1.0) * clampf((1.0 - t) / 0.2, 0.0, 1.0))
		arm.points_to = Vector3(0, 1, 0.05)
		arm.elbow = Vector3(13, 22, 8 - pull * 3.0)
		return
	var at := blow_angle(t)
	var reach := blow_reach(t)
	var high := lerpf(33.0, 17.0, smoothstep(0.26, 0.5, t))
	var out := Vector3(sin(at) * reach, high, cos(at) * reach)
	var arrive := smoothstep(0.0, 0.16, t)
	var leave := spring(clampf((t - 0.62) / 0.38, 0.0, 1.0))
	arm.hand = rest.lerp(out, arrive).lerp(rest, leave)
	arm.elbow = Vector3(sin(at + 0.7) * reach * 0.72, high + 3.0, cos(at + 0.7) * reach * 0.72).lerp(arm.elbow, leave)
	var flying := Vector3(sin(at - 0.25), 0.15 + 0.9 * (1.0 - smoothstep(0.2, 0.36, t)), cos(at - 0.25))
	arm.points_to = arm.points_to.lerp(flying, arrive * (1.0 - leave))


## Where the arm is in its turn around the body: 0 is straight ahead.
static func blow_angle(t: float) -> float:
	if t < 0.3:
		return lerpf(1.2, 2.5, smoothstep(0.0, 0.3, t))
	return lerpf(2.5, -1.0, smoothstep(0.28, 0.52, t))


## How far the hand is from the middle of the body.
static func blow_reach(t: float) -> float:
	if t < 0.3:
		return lerpf(13.0, 16.0, t / 0.3)
	if t < 0.44:
		return lerpf(16.0, 31.0, smoothstep(0.3, 0.44, t))
	return lerpf(31.0, 15.0, spring(clampf((t - 0.44) / 0.4, 0.0, 1.0)))


## Both hands up and shaking, while the spell comes.
func _raise(arm: Arm, side: float, lift: float) -> void:
	var shake := Vector3(sin(_time * 9.0 + side), cos(_time * 11.0), 0) * 0.8 * lift
	arm.hand = arm.hand.lerp(Vector3(side * 14.0, 47.0, 5.0), Puppet.spring(lift)) + shake
	arm.elbow = arm.elbow.lerp(Vector3(side * 20.0, 30.0, 2.0), lift)
	arm.points_to = arm.points_to.lerp(Vector3(side * 0.4, 1.0, 0.0), lift)


## Seen from one side, the near shoulder would be drawn on the belt and the far
## one on the chin, because what is nearer goes lower: this puts them back.
func _near_lift(pen: PuppetPen, from: Vector3) -> Vector3:
	return Vector3(0, pen.depth_of(from) * 0.42, 0)


func _draw_arm(pen: PuppetPen, side: float, arm: Arm, up: Callable, holds: String, blow: float) -> void:
	var from: Vector3 = up.call(Vector3(side * ARM.x, ARM.y, 0))
	var lift := _near_lift(pen, from)
	from += lift
	var hand: Vector3 = up.call(arm.hand) + lift
	var elbow: Vector3 = up.call(arm.elbow) + lift
	# What it wins in length it loses in thickness.
	arm.longer = from.distance_to(hand) / arm_rest()
	var thick := clampf(ARM_WIDTH / sqrt(maxf(arm.longer, 0.6)), 1.9, 3.3)
	# The whole arm goes behind the body, and what is nearer than it, over it
	# again: turning or swinging, the arm comes out little by little from the hand
	# to the shoulder. With both hands up for a spell only the side counts.
	var plane := NEARER + pen.depth_of(Vector3(0, 0, (from.z + hand.z) / 2.0 * action.cast_lift()))
	var hand_over := smoothstep(plane - 2.0, plane + 2.0, pen.depth_of(hand))
	var stretch := 1.25 if blow > 0.3 and blow < 0.55 else 1.0
	var out := pen.nearer(from, elbow, hand, plane)
	for over: bool in [false, true]:
		if (out == 0.0 and hand_over == 0.0) if over else (out == 1.0 and hand_over == 1.0):
			continue  # nothing of it is there, or the other hides it all
		pen.group(from, 8.0 if over else -8.0, true)
		if not over or hand_over > 0.0:
			if holds != "" and holds != "shield":
				_draw_weapon(pen, holds, hand, arm.points_to.normalized(), stretch, blow, not over)
			if over:
				pen.fade_group(hand_over)
		if over:
			pen.limb_over(from, elbow, hand, thick + 0.3, thick, _wear["torso"], plane)
		else:
			pen.limb(from, elbow, hand, thick + 0.3, thick, _wear["torso"])
		if not over or hand_over > 0.0:
			pen.ball(hand, Vector3.ONE * HAND, _skin, true, true, hand_over if over else 1.0)
	if holds == "shield":
		var at := hand + Vector3(side * 1.0, 1.5, 3.0)
		# Over the body it hides its arm, and behind it the arm hides it: always, or
		# the hand would come and go while they turn.
		pen.group(Vector3.ZERO, 20.0 if pen.depth_of(at) > 0.0 else -20.0)
		pen.ball(at, Vector3(8.2, 9.2, 3.2), _wear["trim"])
		pen.on_surface(at, Vector3(0, 0, 2.6), Vector2(5.6, 6.6), _wear["torso"])
		pen.on_surface(at, Vector3(0, 0, 3.0), Vector2(2.0, 2.2), _wear["trim"].lightened(0.3))


func _draw_weapon(pen: PuppetPen, kind: String, hand: Vector3, dir: Vector3, stretch: float, blow: float, shines := true) -> void:
	var long: float = BLADE[kind] * stretch
	var tip := hand + dir * long
	var across := dir.cross(Vector3(0, 0.3, 1)).normalized()
	match kind:
		"sword", "dagger":
			var thick := 2.7 if kind == "sword" else 2.0
			pen.limb(hand, hand + dir * long * 0.5, tip, thick, 0.9, STEEL)
			pen.limb(hand - dir * 3.0, hand, hand + dir * 1.0, 1.5, 1.5, WOOD)
			pen.limb(hand + dir * 3.4 - across * 4.0, hand + dir * 3.4, hand + dir * 3.4 + across * 4.0, 1.4, 1.4, Color("f0b83c"))
		"hammer", "mace":
			pen.limb(hand - dir * 4.0, hand, tip, 1.5, 1.5, WOOD)
			if kind == "hammer":
				pen.limb(tip - across * 5.0, tip, tip + across * 5.0, 4.2, 4.2, STEEL.darkened(0.12))
			else:
				pen.ball(tip, Vector3.ONE * 4.8, STEEL.darkened(0.25))
		"staff":
			pen.limb(hand - dir * 13.0, hand, tip, 1.6, 1.8, WOOD)
			var gem: Color = _wear.get("gem", Color("6fe3ff"))
			pen.ball(tip, Vector3.ONE * 3.6, gem)
			if shines:
				pen.glow(pen.project(tip), Vector2.ONE * (11.0 + breath()), Color(gem, 0.38))
		"spear":
			pen.limb(hand - dir * 14.0, hand, tip, 1.4, 1.4, WOOD)
			pen.limb(tip, tip + dir * 4.0, tip + dir * 9.0, 2.8, 0.5, STEEL)
		"bow":
			var a := hand + dir * long
			var b := hand - dir * long
			var pull := clampf(blow / 0.45, 0.0, 1.0) if blow >= 0.0 and blow < 0.5 else 0.0
			var string := hand + Vector3(0, 0, -3.0 - pull * 12.0)
			for end: Vector3 in [a, b]:
				pen.limb(string, (string + end) / 2, end, 0.45, 0.45, Color("f6f0dc"), false, false)
			pen.limb(a, hand + Vector3(0, 0, 9), b, 1.5, 1.5, WOOD)
			if blow >= 0.0 and blow < 0.8:  # the arrow, and how it leaves
				var gone := maxf(0.0, blow - 0.5) * 160.0
				pen.limb(string + Vector3(0, 0, gone), hand + Vector3(0, 0, gone), hand + Vector3(0, 0, 8.0 + gone), 0.8, 0.8, STEEL)


## The path of the weapon that is still in the eye after the blow.
func _draw_trail(pen: PuppetPen, t: float, up: Callable) -> void:
	var weapon: String = _wear.get("weapon", "")
	if weapon == "bow" or t < 0.32 or t > 0.56:
		return
	var fade := 1.0 - smoothstep(0.46, 0.56, t)
	var long: float = BLADE[weapon] * 1.25 if weapon != "" else 5.0
	# Where the middle of the blade was, half way and now.
	var path: Array[Vector2] = []
	var last := Vector3.ZERO
	for past: float in [maxf(0.3, t - 0.13), maxf(0.3, t - 0.06), t]:
		var at := blow_angle(past) - 0.22
		var far := blow_reach(minf(past, 0.46)) + long * 0.55
		last = up.call(Vector3(sin(at) * far, lerpf(33.0, 17.0, smoothstep(0.26, 0.5, past)), cos(at) * far))
		path.append(pen.project(last))
	var gone := path[0].distance_to(path[2])
	if gone < 7.0:
		return
	pen.group(last, -2.0)  # behind the head when it hits towards the other side
	# The curve has to go through the middle one, not only towards it.
	pen.trail(path[0], path[1] * 2.0 - (path[0] + path[2]) / 2.0, path[2], 0.5, minf(long * 0.36, gone * 0.3), Color(1.0, 0.98, 0.88, 0.8 * fade))


func _draw_magic(pen: PuppetPen, strong: Arm, weak: Arm, lift: float, up: Callable) -> void:
	var color: Color = _wear.get("gem", _wear["trim"])
	for arm: Arm in [strong, weak]:
		var at := pen.project(up.call(arm.hand + Vector3(0, 5, 0)))
		var size := (9.0 + sin(_time * 14.0) * 1.5) * lift
		pen.glow(at, Vector2.ONE * size * 1.7, Color(color, 0.5 * lift))
		pen.glow(at, Vector2.ONE * size * 0.7, Color(1, 1, 1, 0.9 * lift))
