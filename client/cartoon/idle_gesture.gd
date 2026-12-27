class_name IdleGesture
extends RefCounted
## What a person does now and then while standing still: looking round, a
## stretch, a squat... It keeps the time, chooses the next one and says how each
## one moves the body; CharacterPuppet turns that into its pose.
##
## Only the look of the client: nobody else has to see the same gesture.

## Every gesture and how long it takes, in seconds.
const SECONDS := {
	"look_around": 3.0,
	"stretch": 3.0,
	"squat": 2.5,
	"yawn": 2.8,
	"scratch_head": 2.5,
	"shift_weight": 4.0,
	"tap_foot": 2.8,
	"roll_shoulders": 2.6,
	"admire_weapon": 3.0,
	"hop": 2.0,
	"shrug": 1.9,
}
## Seconds of only breathing between two of them.
const LEAST_REST := 3.0
const MOST_REST := 9.0
## One that is cut leaves the body in this time, whatever comes next.
const LEAVE_SECONDS := 0.12
## The first gesture that a new puppet does does not wait for the whole rest.
const FIRST_REST := 1.0
const HIP_ELBOW := Vector3(21.0, 18.5, -2.0)


## How a gesture moves the body. All to zero: only standing.
class Pose:
	var hop := 0.0  # everything off the ground
	var drop := 0.0  # the body comes down over its legs
	var sway := Vector3.ZERO  # the body, hips and all
	var lean := Vector3.ZERO  # the same, more the higher it is
	var twist := 0.0  # of the chest, in radians
	var stretch := 0.0  # taller and thinner, or the other way round
	var head := Vector3.ZERO  # radians: nods forward, turns to its left, tilts to its right
	var neck := Vector3.ZERO  # how far the head goes from its place
	var knees := 0.0  # how far out they bend
	var feet: Array[Vector3] = [Vector3.ZERO, Vector3.ZERO]  # weak side, strong side
	var hands: Array[Hand] = [Hand.new(), Hand.new()]
	var mouth_open := 0.0
	var eyes_shut := 0.0


	## Adds [param other], only [param share] of it.
	func add(other: Pose, share: float) -> void:
		hop += other.hop * share
		drop += other.drop * share
		sway += other.sway * share
		lean += other.lean * share
		twist += other.twist * share
		stretch += other.stretch * share
		head += other.head * share
		neck += other.neck * share
		knees += other.knees * share
		mouth_open = maxf(mouth_open, other.mouth_open * share)
		eyes_shut = maxf(eyes_shut, other.eyes_shut * share)
		for i in 2:
			feet[i] += other.feet[i] * share
			if other.hands[i].share * share > hands[i].share:
				var mine := hands[i].share
				hands[i] = other.hands[i]
				hands[i].share = maxf(mine, hands[i].share * share)


## Where a hand goes, and how much it has left its place for it.
class Hand:
	var share := 0.0
	var at := Vector3.ZERO  # of the body, or from the middle of the head, in heads
	var on_head := false
	var elbow := Vector3.ZERO  # of the body
	var points_to := Vector3.ZERO  # the weapon; zero: as it was


## One gesture on its way.
class Doing:
	var what := ""
	var time := 0.0
	var side := 1.0  # the hand, or the foot, that does it


## What it is doing now; empty while it only breathes.
var current: String:
	get: return _now.what if _now != null else ""
## Which of its hands hold something: weak side, strong side.
var holds: Array[String] = ["", ""]
## A hat that hands do not go through.
var tall_hat := false

var _random := RandomNumberGenerator.new()
var _now: Doing
var _before: Doing  # the one that has been cut
var _left := 0.0  # how much of it is still there, from 1 to 0
var _rest := 0.0
var _last := ""
var _yaw := 0.0


func _init(seed_value: float = 0.0) -> void:
	_random.seed = hash(seed_value)
	_rest = _random.randf_range(FIRST_REST, MOST_REST)


## Whether it can do [param what] with what it has in its hands.
func suits(what: String) -> bool:
	match what:
		"scratch_head": return holds[0] == "" or holds[1] == ""
		"admire_weapon": return holds[1] != ""
	return SECONDS.has(what)


func names() -> Array[String]:
	var all: Array[String] = []
	all.assign(SECONDS.keys().filter(suits))
	return all


## Starts [param what] now. Returns false if it does not know it, or it does not
## go with what it holds. [param yaw]: towards where it looks.
func play(what: String, yaw: float) -> bool:
	if not suits(what):
		return false
	cut()
	_yaw = yaw
	_now = Doing.new()
	_now.what = what
	_now.side = _pick_side(what)
	_last = what
	return true


## Leaves what it was doing, and rests for a while before the next one.
func cut() -> void:
	_rest = _random.randf_range(LEAST_REST, MOST_REST)
	if _now != null:
		_before = _now
		_left = 1.0
		_now = null


## [param still]: standing with nothing else to do, looking towards [param yaw].
func advance(delta: float, still: bool, yaw: float) -> void:
	_left = move_toward(_left, 0.0, delta / LEAVE_SECONDS)
	if _left == 0.0:
		_before = null
	if not still:
		if _now != null or _rest < LEAST_REST:
			cut()
		return
	_yaw = yaw
	if _now != null:
		_now.time += delta
		if _now.time >= SECONDS[_now.what]:
			_now = null
			_rest = _random.randf_range(LEAST_REST, MOST_REST)
		return
	_rest -= delta
	if _rest <= 0.0:
		var others := names().filter(func(what: String) -> bool: return what != _last)
		play(others[_random.randi() % others.size()], yaw)


func is_moving() -> bool:
	return _now != null or _before != null


## How the body is now; null if it only breathes. It changes nothing, so it can
## be asked from the threads of PuppetStage.
func pose() -> Pose:
	if not is_moving():
		return null
	var all := Pose.new()
	if _before != null:
		all.add(_pose_of(_before), smoothstep(0.0, 1.0, _left))
	if _now != null:
		all.add(_pose_of(_now), 1.0)
	return all


## An empty hand if there is one; with both, the one nearer to us, or any.
func _pick_side(what: String) -> float:
	if what not in ["shift_weight", "look_around"]:
		if holds[0] == "" and holds[1] != "":
			return -1.0
		if holds[1] == "" and holds[0] != "":
			return 1.0
		if _is_sideways():
			return -signf(sin(_yaw))
	return -1.0 if _random.randf() < 0.5 else 1.0


func _pose_of(doing: Doing) -> Pose:
	var p := Pose.new()
	var t := doing.time
	match doing.what:
		"look_around": _look_around(p, t, doing.side)
		"stretch": _stretch(p, t)
		"squat": _squat(p, t)
		"yawn": _yawn(p, t, doing.side)
		"scratch_head": _scratch_head(p, t, doing.side)
		"shift_weight": _shift_weight(p, t, doing.side)
		"tap_foot": _tap_foot(p, t, doing.side)
		"roll_shoulders": _roll_shoulders(p, t)
		"admire_weapon": _admire_weapon(p, t)
		"hop": _hop(p, t)
		"shrug": _shrug(p, t)
	return p


# --- Time -------------------------------------------------------------------------

## From 0 to 1 and back, going past both and settling, like rubber.
static func _held(t: float, from: float, to: float, quick := 0.45) -> float:
	return _pop((t - from) / quick) - _pop((t - to) / quick)


static func _pop(t: float) -> float:
	if t <= 0.0 or t >= 1.0:
		return 0.0 if t <= 0.0 else 1.0
	var soft := t * t * 1.15 / (t + 0.15)  # it does not start at full speed
	return lerpf(Puppet.spring(soft), 1.0, t * t * t)


## The same without going past: for what must stay where it arrives.
static func _smooth(t: float, from: float, to: float, quick := 0.3) -> float:
	return smoothstep(from, from + quick, t) - smoothstep(to, to + quick, t)


## A bump: the little move the other way before a big one, or a breath.
static func _bump(t: float, from: float, to: float) -> float:
	return pow(sin(PI * clampf((t - from) / (to - from), 0.0, 1.0)), 2.0)


# --- Hands ------------------------------------------------------------------------

func _hold_of(side: float) -> String:
	return holds[1 if side > 0.0 else 0]


## Whether we see it from one side: what moves to the sides does not show.
func _is_sideways() -> bool:
	return absf(sin(_yaw)) > 0.5


func _is_from_behind() -> bool:
	return cos(_yaw) < -0.3


## Where a hand rests on the hip: on the side of the body that we see.
func _hip() -> Vector3:
	return Vector3(12.0, 13.5 if _is_from_behind() else 14.5, -1.0 if _is_from_behind() else 7.0)


## A staff or a spear stands on the ground: that hand stays on it.
func _is_planted(side: float) -> bool:
	return _hold_of(side) in ["staff", "spear"]


func _hand(p: Pose, side: float, share: float, at: Vector3, elbow: Vector3, on_head := false, points_to := Vector3.ZERO) -> void:
	var hand := p.hands[1 if side > 0.0 else 0]
	hand.share = clampf(share, 0.0, 1.25)
	hand.at = Vector3(at.x * side, at.y, at.z)
	hand.elbow = Vector3(elbow.x * side, elbow.y, elbow.z)
	hand.on_head = on_head
	hand.points_to = Vector3(points_to.x * side, points_to.y, points_to.z)


# --- The gestures -----------------------------------------------------------------

## To one side, a good look, and to the other.
func _look_around(p: Pose, t: float, side: float) -> void:
	var one := _held(t, 0.2, 1.25, 0.4)
	var other := _held(t, 1.35, 2.45, 0.45)
	var way := (one - other - 0.15 * _bump(t, 0.0, 0.25)) * side
	p.head = Vector3(-0.08 * (one + other), way * 1.0, -way * 0.08)
	p.twist = way * 0.28
	p.lean = Vector3(way * 2.2, 0, 1.0 * (one + other))
	p.stretch = 0.03 * (one + other)


## Down first, then as long as it can, shaking, and back with a bounce.
func _stretch(p: Pose, t: float) -> void:
	var down := _bump(t, 0.0, 0.5)
	var long := _held(t, 0.3, 2.05, 0.8)
	var arms := _smooth(t, 0.25, 2.05, 0.5)
	var shake := sin(t * 38.0) * _smooth(t, 1.0, 1.9)
	p.drop = 3.0 * down - 1.2 * long
	p.stretch = -0.1 * down + 0.13 * long
	p.head = Vector3(0.12 * down - 0.3 * long, 0, 0.16 * sin((t - 0.4) * 2.6) * long)
	p.lean = Vector3(3.2 * sin((t - 0.4) * 2.6) * long, 0, -1.6 * long)
	p.eyes_shut = _smooth(t, 0.4, 2.1)
	for side: float in [-1.0, 1.0]:
		if _is_planted(side):
			continue
		var jitter := Vector3(shake * 0.5, shake * 0.3, 0)
		if _hold_of(side) == "":
			var out := 1.35 if tall_hat else 0.62
			_hand(p, side, arms, Vector3(out, 1.75, -0.1) + jitter * 0.1, Vector3(21, 36, -1), true)
		else:  # what it holds goes out to its side, far from the head
			_hand(p, side, arms, Vector3(24, 29, 1) + jitter, Vector3(18, 21, -2), false, Vector3(0.9, 0.7, 0.1))


## One slow squat with the arms ahead, and up with a jump.
func _squat(p: Pose, t: float) -> void:
	var ready := _bump(t, 0.0, 0.35)
	var down := _smooth(t, 0.25, 1.45, 0.35)
	var bounce := sin((t - 0.6) * 9.0) * exp(-(t - 0.6) * 3.0) * _smooth(t, 0.6, 1.3, 0.1)
	var up := _bump(t, 1.6, 2.1)
	p.drop = 7.0 * down + 1.2 * bounce - 1.2 * ready
	p.stretch = 0.05 * ready - 0.1 * down - 0.04 * bounce + 0.09 * up
	p.hop = 3.0 * up
	p.knees = 6.0 * down
	p.lean = Vector3(0, 0, 2.0 * down)
	p.head = Vector3(-0.1 * down, 0, 0)
	for side: float in [-1.0, 1.0]:
		p.feet[1 if side > 0.0 else 0] = Vector3(side * 3.6, 0, 0.0 if _is_from_behind() else 3.6) * down
		if _is_planted(side):
			continue
		if _hold_of(side) in ["", "shield"]:
			_hand(p, side, down, Vector3(10.5, 25, 18), Vector3(18, 20, 8))
		else:
			_hand(p, side, down, Vector3(19, 19, 6), Vector3(18, 21, -1), false, Vector3(0.8, 0.5, 0.4))


## A deep breath with the head back and a hand to the mouth, and awake again.
func _yawn(p: Pose, t: float, side: float) -> void:
	var breath := _smooth(t, 0.25, 1.7, 0.6)
	var awake := _smooth(t, 2.1, 2.45, 0.1)
	p.stretch = 0.07 * breath - 0.05 * _bump(t, 1.8, 2.4)
	p.drop = 1.5 * _bump(t, 1.8, 2.5)
	p.head = Vector3(-0.34 * breath + 0.14 * _bump(t, 1.8, 2.4), sin(t * 30.0) * 0.16 * awake, -0.12 * breath * side)
	p.lean = Vector3(0, 0, -2.2 * breath)
	p.mouth_open = _smooth(t, 0.4, 1.55, 0.45)
	p.eyes_shut = _smooth(t, 0.5, 1.7, 0.3)
	if _hold_of(side) == "":
		var pat := 0.06 * absf(sin(t * 9.0)) * _smooth(t, 0.9, 1.5)
		_hand(p, side, _smooth(t, 0.3, 1.75, 0.35), Vector3(0.2, -0.62, 1.25 + pat), Vector3(13.5, 25, 8), true)
	elif not _is_planted(side):
		_hand(p, side, breath, Vector3(18, 13.5, 1), Vector3(19, 19, -4))


## The head leans on the hand that scratches it.
func _scratch_head(p: Pose, t: float, side: float) -> void:
	var up := _smooth(t, 0.1, 2.0, 0.35)
	var nails := _smooth(t, 0.45, 1.85, 0.15) * sin(t * 26.0)
	p.head = Vector3(0.12 * up, -0.22 * up * side, -0.24 * up * side + 0.03 * nails)
	p.lean = Vector3(-1.6 * side * up, 0, 0)
	p.eyes_shut = 0.35 * up
	p.stretch = 0.012 * nails
	# From behind, it is the back of the head that we see it scratch.
	var at := Vector3(1.02, -0.35, 0.7) if tall_hat else Vector3(0.78, 1.12, 0.3)
	if _is_from_behind():
		at = Vector3(0.85, -0.3, -1.2) if tall_hat else Vector3(0.55, 0.5, -1.35)
	_hand(p, side, up, at + Vector3(0.1, 0.16, 0) * nails, Vector3(17, 24, 4) if tall_hat else Vector3(22, 30, 1), true)


## The hips go over one leg, and then over the other.
func _shift_weight(p: Pose, t: float, side: float) -> void:
	var one := _held(t, 0.15, 1.8, 0.5)
	var other := _held(t, 1.85, 3.45, 0.5)
	var way := (one - other) * side
	# Seen from one side it rocks from its heels to its toes.
	var across := Vector3(0, 0, 1) if _is_sideways() else Vector3(1, 0, 0)
	p.sway = across * 4.2 * way
	p.lean = across * -5.5 * way
	p.drop = 1.3 * (absf(one) + absf(other)) + 1.0 * _bump(t, 1.7, 2.3)
	p.head = Vector3(0, 0.12 * way, 0.14 * way)
	p.stretch = -0.03 * (one + other)
	# The leg with no weight rests on its toes, a little ahead.
	for foot: float in [-1.0, 1.0]:
		var free := clampf(-way * foot, 0.0, 1.0)
		p.feet[1 if foot > 0.0 else 0] = Vector3(foot * 2.4, 0.9, 2.0) * free
		if _hold_of(foot) == "":  # and this hand, on the hip that goes out
			_hand(p, foot, clampf(way * foot, 0.0, 1.0), _hip(), HIP_ELBOW)


## Hands on hips, and a foot that has been waiting for too long.
func _tap_foot(p: Pose, t: float, side: float) -> void:
	var on := _smooth(t, 0.1, 2.35, 0.3)
	var beat := pow(absf(sin(PI * (t - 0.45) / 0.36)), 1.5) * _smooth(t, 0.45, 2.2, 0.05)
	p.feet[1 if side > 0.0 else 0] = Vector3(side * 2.6 * on, 3.4 * beat, 3.4 * on)
	p.sway = Vector3(-1.6 * side * on, 0, 0)
	p.lean = Vector3(-1.4 * side * on, 0, -1.0 * on)
	p.head = Vector3(-0.05 * on + 0.07 * beat, 0.3 * side * on, -0.16 * side * on)
	p.stretch = 0.02 * beat
	for hand: float in [-1.0, 1.0]:
		if _hold_of(hand) == "":
			_hand(p, hand, on, _hip(), HIP_ELBOW)


## Two turns of the shoulders and the neck, to loosen them.
func _roll_shoulders(p: Pose, t: float) -> void:
	var on := _smooth(t, 0.05, 2.2, 0.3)
	var turn := (t - 0.1) / 1.1 * TAU
	p.twist = 0.42 * sin(turn) * on
	p.head = Vector3(0.12 * cos(turn), -0.2 * sin(turn), 0.26 * sin(turn)) * on
	p.neck = Vector3(0, -1.2 + 1.2 * cos(turn), 0) * on
	p.stretch = 0.045 * -cos(turn) * on
	p.eyes_shut = on
	for side: float in [-1.0, 1.0]:
		if _is_planted(side):
			continue
		# Elbows out and round, one half a turn after the other.
		var a := turn + (0.0 if side > 0.0 else PI)
		_hand(p, side, on, Vector3(15.0, 15.0 + 3.0 * sin(a), (7.0 if _hold_of(side) == "shield" else 3.0) + 2.0 * cos(a)), Vector3(20.5, 20.0 + 7.0 * sin(a), 6.0 * cos(a)))


## Brings its weapon up, turns it in the light and gives it a nod.
func _admire_weapon(p: Pose, t: float) -> void:
	var up := _held(t, 0.2, 2.4, 0.45)
	var steady := _smooth(t, 0.2, 2.35, 0.3)
	var turn := sin((t - 0.7) * 4.2) * _smooth(t, 0.7, 2.0, 0.2)
	var nod := _bump(t, 1.95, 2.35)
	p.head = Vector3(-0.06 * steady + 0.24 * nod, 0.62 * steady, -0.16 * steady)
	p.lean = Vector3(-1.6 * steady, 0, 0)
	p.twist = 0.16 * steady
	p.drop = 1.4 * _bump(t, 0.0, 0.35)
	p.stretch = 0.03 * up
	if _is_planted(1.0):  # off the ground: its stone, at the height of the eyes
		_hand(p, 1.0, up, Vector3(17, 17.5, 8), Vector3(20, 15, 0), false, Vector3(0.12 + 0.2 * turn, 1.0, 0.15))
	else:
		_hand(p, 1.0, up, Vector3(18, 23, 9), Vector3(22, 14, 2), false, Vector3(0.25 + 0.45 * turn, 1.0, 0.15))


## Three little jumps to warm up.
func _hop(p: Pose, t: float) -> void:
	var on := _smooth(t, 0.05, 1.7, 0.2)
	var beat := (t - 0.25) / 0.46
	var air := maxf(0.0, sin(beat * TAU - PI / 2.0) + 0.35) / 1.35 if beat > 0.0 and beat < 3.0 else 0.0
	var ground := maxf(0.0, cos(beat * TAU)) * _smooth(t, 0.1, 1.6, 0.15)
	p.hop = 6.0 * air
	p.drop = 2.2 * ground
	p.stretch = 0.07 * air - 0.09 * ground
	p.knees = 2.0 * ground
	p.head = Vector3(0.08 * ground - 0.05 * air, 0, 0)
	p.neck = Vector3(0, 0.8 * air - 0.8 * ground, 0)
	for side: float in [-1.0, 1.0]:
		p.feet[1 if side > 0.0 else 0] = Vector3(0, 0, -2.0 * air)
		if not _is_planted(side):
			_hand(p, side, on, Vector3(16.5, 17.0 + 4.0 * air - 1.5 * ground, 7), Vector3(20, 15, -4))


## Who knows.
func _shrug(p: Pose, t: float) -> void:
	var up := _held(t, 0.2, 1.25, 0.5)
	p.drop = 1.5 * _bump(t, 0.0, 0.35)
	p.neck = Vector3(0, -3.2 * up, 0)
	p.head = Vector3(0, 0, 0.24 * up)
	p.stretch = 0.05 * up
	for side: float in [-1.0, 1.0]:
		if _hold_of(side) == "":
			_hand(p, side, up, Vector3(22.5, 23, 11), Vector3(18, 11, 3))
		elif not _is_planted(side):
			_hand(p, side, up, Vector3(20.5, 18.5, 6), Vector3(18, 12, -1))
