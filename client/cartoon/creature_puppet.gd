class_name CreaturePuppet
extends CharacterPuppet
## A creature. Its card in data/creatures_cartoon.json says of which kind it is
## and its measures and colours; there is one build function per kind, so a new
## animal is a few lines of data. Those with the body of a person are drawn as one.

const CARDS_PATH := "res://data/creatures_cartoon.json"
const BOSSES_PATH := "res://data/bosses_cartoon.json"
const SHAPES := "res://cartoon/bosses/%s.gd"
## Something to draw while a creature has no card: a plain blob with eyes.
const UNKNOWN := {"kind": "wisp", "fat": 9.0, "color": "b08fd0", "core": "e6d6f5", "high": 11.0, "plain": true}
## The server's sprite_key ("creature/boar") -> card. Names that differ go here.
const ALIASES := {"wolf_grey": "wolf", "bandit": "highwayman", "rat": "plague_rat", "raven": "crow",
	"drowned": "draugr", "plague_revenant": "wraith", "stone_giant": "giant", "cuelebre": "lindworm",
	"santa_compana": "wraith", "breach_goblin": "kobold", "breach_goblin_chief": "kobold"}
## The mock uses different IDs. A server reply always overrides the local index.
const MOCK_ART := {1: "mob.boar", 2: "mob.wolf"}
const ART_INDEX := "res://assets/creature_art.json"

static var _cards := {}
static var _bosses := {}
static var _initial_art := {}

var key := ""
## The phase of its fight, if it is a boss: some change their shape with it.
var phase := 0
var _template_id := 0
var _shape: BossShape  # only of those with a body of their own
var _card := {}
var _kind := ""
var _color := Color.WHITE
var _belly := Color.WHITE
var _eyes := Color.WHITE


static func cards() -> Dictionary:
	if _cards.is_empty():
		_cards = JSON.parse_string(FileAccess.get_file_as_string(CARDS_PATH))["creatures"]
	return _cards


## The card of a key ("mob.wolf@white"), with what its variant changes; empty if there is none.
static func card_for(art: String) -> Dictionary:
	var card: Dictionary = cards().get(art.get_slice("@", 0), {})
	if art.contains("@") and card.has("variants"):
		return card.merged(card["variants"].get(art.get_slice("@", 1), {}), true)
	return card


static func bosses() -> Dictionary:
	if _bosses.is_empty():
		_bosses = JSON.parse_string(FileAccess.get_file_as_string(BOSSES_PATH))["bosses"]
	return _bosses


## The card of a boss in a phase of its fight; empty for everybody else.
static func boss_card(template_id: int, in_phase := 0) -> Dictionary:
	var own: Dictionary = bosses().get(str(template_id), {})
	if own.is_empty():
		return {}
	var card := card_for(own["like"]).merged(own, true) if own.has("like") else own
	return card.merged(own.get("phases", {}).get(str(in_phase), {}), true)


static func art_for(sprite_key: String) -> String:
	if sprite_key.begins_with("mob.") or sprite_key.begins_with("mount.") or sprite_key.begins_with("pet."):
		return sprite_key
	var creature := sprite_key.get_file()  # "creature/boar" -> "boar"
	return "mob." + ALIASES.get(creature, creature)


## What we think a creature is until the server says it.
static func initial_art(template_id: int) -> String:
	if Game.args.use_mock:
		return MOCK_ART.get(template_id, "")
	if _initial_art.is_empty() and FileAccess.file_exists(ART_INDEX):
		_initial_art = JSON.parse_string(FileAccess.get_file_as_string(ART_INDEX))
	return _initial_art.get(str(template_id), "")


## [param sprite_key]: art id from the creature template ("mob.boar"); empty
## falls back to the template table.
func setup_creature(template_id: int, sprite_key: String = "") -> void:
	key = art_for(sprite_key) if sprite_key != "" else initial_art(template_id)
	_template_id = template_id
	_card = boss_card(template_id, phase)
	if _card.is_empty():
		_card = card_for(key)
	provisional = _card.is_empty()
	if provisional:
		_card = UNKNOWN
	_card = painted(_card)
	_kind = _card["kind"]
	size = _card.get("size", 1.0)
	_shape = load(SHAPES % _card["shape"]).new() if _kind == "boss" else null
	if _kind == "person":
		setup(int(_card["race"]), _card["look"])
		body_size *= size
		return
	_color = _card.get("color", Color.WHITE)
	_belly = _card.get("belly", _color)
	_eyes = _card.get("eyes", Color.WHITE)
	body_size = _measure() * size
	settle()


## Whether its look changes in another phase of its fight.
static func changes_in(template_id: int) -> bool:
	return bosses().get(str(template_id), {}).has("phases")


## Until we know what it is there is nothing to draw, not even a provisional figure.
func _is_somebody() -> bool:
	return not _card.is_empty()


func is_person() -> bool:
	return _kind == "person"


## The same, from its art id: the sound of its steps follows its legs.
static func stride_of(art: String) -> float:
	return float(card_for(art).get("stride", STRIDE))


## Pixels it goes in a whole cycle of its legs.
func stride() -> float:
	return float(_card.get("stride", STRIDE))


## Pixels under the water where it swims.
func water_depth() -> int:
	if is_person():
		return EntityView.SUBMERGE_PX
	return clampi(roundi(body_size.y * 0.22), 1, EntityView.SUBMERGE_PX)


## Width and height, without what only sticks out a little.
func _measure() -> Vector2:
	var fat := _n("fat")
	match _kind:
		"boss":
			return _shape.body(_card)
		"quadruped":
			return Vector2(_n("half") * 2.0 + _n("head") + _n("snout"), _n("leg") + fat * 1.5 + _n("neck") + _n("head") * 1.6 + 3.0)
		"bird":
			return Vector2(_n("wing") * 1.5 + fat, _n("high") + fat * 3.0 + 4.0)
		"serpent":
			return Vector2(_n("step") * _n("links") * 0.75 + fat, _n("rear") + _n("head") * 2.0 + 4.0)
		"crawler":
			return Vector2(_n("reach") * 2.0, fat * 2.6 + 6.0)
		"ghost":
			return Vector2(fat * 2.6, _n("high") + fat * 3.6)
		"horror":
			return Vector2(_n("reach") * 1.7, fat * 2.4 * _n("tall", 1.0) + 14.0)
	return Vector2(fat * 2.4, _n("high") + fat * 2.0)


func light() -> Color:
	if _kind == "wisp" and not provisional and action.kind != UnitAction.Kind.DEATH:
		return Color(_color, 0.8 + 0.1 * breath())
	return super()


func face_area() -> Rect2:
	var fat := _n("fat")
	var middle := 0.0
	var side := 0.0
	match _kind:
		"person": return super()
		"boss":
			var face: Vector3 = _shape.face(_card) * size
			return Rect2(face.x - face.z / 2.0, -face.y - face.z / 2.0, face.z, face.z)
		"quadruped":
			side = _n("head") * 3.2 + 2.0
			middle = _n("leg") + fat * 1.05 + _n("neck") + _n("head") * 0.35 - fat * 0.3
		"serpent":
			side = _n("head") * 3.4 + 4.0
			middle = fat + _n("rear")
		"bird":
			side = fat * 3.6
			middle = _n("high") + fat * 1.4
		"ghost":
			side = fat * 2.8
			middle = _n("high") + fat * 2.7
		_:
			side = maxf(fat * 2.8, 12.0)
			middle = _n("high") + fat * (1.2 if _kind == "crawler" else (1.0 * _n("tall", 1.0) if _kind == "horror" else 0.0))
	return Rect2(-side / 2.0, -middle - side / 2.0, side, side)


## On its side seen from the front, and paws up seen from one side: lying on
## its side it would look as if it stood on its tail.
func fall_turn() -> float:
	match _kind:
		"boss": return _shape.fall_turn()
		"quadruped": return PI * (0.97 if absf(sin(_yaw)) > 0.5 else 0.47)
		"crawler", "bird", "horror": return PI * 0.96
		"serpent": return 0.0  # it just drops its head
	return super()


func lying_height() -> float:
	var fat := _n("fat")
	match _kind:
		"bird": return fat * 2.0 + 3.0
		"crawler": return fat * 2.2
		"horror": return fat * 1.9 * _n("tall", 1.0) + 4.0
		"quadruped": return _n("leg") + fat * 1.7
	return super()


func _n(what: String, otherwise := 0.0) -> float:
	return float(_card.get(what, otherwise))


func build(pen: PuppetPen) -> void:
	match _kind:
		"person": super(pen)
		"quadruped": _quadruped(pen)
		"bird": _bird(pen)
		"serpent": _serpent(pen)
		"crawler": _crawler(pen)
		"ghost": _ghost(pen)
		"horror": _horror(pen)
		"boss": _shape.draw(self, pen, _card)
		_: _wisp(pen)


func _cycle() -> float:
	return walked / stride() * TAU


## How far it throws itself forward in a blow, and how open its mouth is.
func _lunge() -> float:
	var t := action.progress(UnitAction.Kind.ATTACK)
	return _blow_push(t) if t >= 0.0 else 0.0


func _bite() -> float:
	var t := action.progress(UnitAction.Kind.ATTACK)
	return sin(PI * clampf((t - 0.15) / 0.4, 0.0, 1.0)) if t >= 0.0 else 0.0


# --- On four legs ---------------------------------------------------------------------

func _quadruped(pen: PuppetPen) -> void:
	var half := _n("half")
	var leg := _n("leg")
	var fat := _n("fat")
	var step := _cycle()
	var going := maxf(effort(), 0.35) if moving else 0.0
	var push := _lunge()
	var gallop := sin(step) * going
	var hop := absf(sin(step / 2.0)) * 7.0 if moving and _card.get("hop", false) else 0.0
	var bob := (absf(cos(step)) * 1.8 * going if moving else breath() * 0.4) + hop
	# Pulled back it is short and fat; thrown forward, long and thin.
	var stretch := 1.0 + push * 0.24 + gallop * 0.07
	var thin := 1.0 / sqrt(stretch)
	var ahead := push * 9.0
	pen.contact(Vector2(0, 0.5), pen.flat_radii(Vector3(fat * 1.15, 1, half + fat * 0.7)) + Vector2(0, 3.0))
	var hip := Vector3(0, leg + fat * 0.55 + bob - gallop * 1.2, -half * 0.62 * stretch + ahead * 0.5)
	var chest := Vector3(0, leg + fat * 0.7 + bob + gallop * 1.2 + maxf(push, 0.0) * 2.0, half * 0.62 * stretch + ahead)
	_draw_paws(pen, step, going, hip, chest, leg, fat)
	_draw_tail(pen, hip + Vector3(0, fat * 0.35, -fat * 0.8), step)
	pen.group(Vector3.ZERO)
	pen.is_the_body()
	pen.ball(hip, Vector3(fat * 0.94 * thin, fat * 0.95 * thin, fat * 1.02), _color, false)
	pen.limb(hip, (hip + chest) / 2 + Vector3(0, 0.8, 0), chest, fat * 0.92 * thin, fat * thin, _color)
	pen.ball(chest, Vector3(fat * 1.02 * thin, fat * 1.02 * thin, fat * 0.95), _color, pen.depth_of(Vector3.BACK) > -0.4)
	pen.on_surface(chest, Vector3(0, -fat * 0.35, fat * 0.8), Vector2(fat * 0.6, fat * 0.62), _belly)
	if _card.has("crest"):
		for i in 4:
			var along := hip.lerp(chest, i / 3.0) + Vector3(0, fat * 0.8, 0)
			pen.limb(along, along + Vector3(0, 3, -1), along + Vector3(0, 5.5, -3), 2.6, 0.5, _card["crest"])
	if _card.get("rider", false):  # the torso that grows out of the nuckelavee's back
		_draw_rider(pen, (hip + chest) / 2 + Vector3(0, fat * 0.8, 0))
	_draw_beast_head(pen, chest, fat, bob)


func _draw_paws(pen: PuppetPen, step: float, going: float, hip: Vector3, chest: Vector3, leg: float, fat: float) -> void:
	var thick := fat * (0.24 if _card.get("thin_legs", false) else 0.36)
	var dark := _color.lerp(PuppetPen.INK, 0.12)
	for end in 2:
		for side: float in [-1.0, 1.0]:
			var root: Vector3 = (chest if end == 0 else hip) + Vector3(side * fat * 0.58, -fat * 0.3, 0)
			# Diagonal pairs when it trots; front and back together when it runs.
			var phase := step + (PI if (side > 0.0) == (end == 0) else 0.0) * (1.0 - going * 0.5) + (0.6 if end == 1 else 0.0)
			var ahead := sin(phase) * leg * (0.35 + 0.3 * going) if moving else 0.0
			var raised := maxf(0.0, cos(phase)) * leg * 0.34 if moving else 0.0
			var paw := Vector3(side * fat * 0.62, thick * 0.55 + raised, root.z + ahead + 1.0)
			pen.group(root, -2.0 if pen.depth_of(Vector3(side, 0, 0)) > -0.3 else -8.0)
			var knee := (root + paw) / 2 + Vector3(0, 0, (2.0 if end == 0 else -2.5) + raised * 0.4)
			pen.limb(root, knee, paw, thick * 1.35, thick * 0.9, _color)
			pen.ball(paw + Vector3(0, 0, 0.8), Vector3(thick * 1.05, thick * 0.7, thick * 1.35), dark, false)


func _draw_tail(pen: PuppetPen, root: Vector3, step: float) -> void:
	var kind: String = _card.get("tail", "")
	var wag := sin(step + 1.0) * 4.0 if moving else sin((_time + _seed) * 3.2) * 3.0
	var color: Color = _card.get("tail_color", _card["color"])
	var fat := _n("fat")
	pen.group(root, -2.0)
	match kind:
		"bushy":
			var tip := root + Vector3(wag, fat * 0.5, -fat * 1.9)
			pen.limb(root, root + Vector3(wag * 0.3, -1, -fat), tip, fat * 0.34, fat * 0.42, color)
			pen.limb(tip, tip + Vector3(wag * 0.2, 2, -2), tip + Vector3(wag * 0.4, 5, -4), fat * 0.4, 0.8, _card.get("tail_tip", _card["color"]))
		"long":
			pen.limb(root, root + Vector3(wag * 0.3, 3, -7 - effort() * 5), root + Vector3(wag, -13 + effort() * 9, -9 - effort() * 6), 2.6, 3.4, color)
		"thin": pen.limb(root, root + Vector3(wag * 0.5, 2, -6), root + Vector3(wag, 8, -9), 1.5, 1.0, color)
		"rat": pen.limb(root, root + Vector3(wag, -4, -8), root + Vector3(-wag, -2, -18), 1.6, 0.6, Color("e8a0a0"))
		"stub": pen.ball(root + Vector3(wag * 0.2, 0.5, 0), Vector3.ONE * fat * 0.32, _belly)
		"lizard": pen.limb(root + Vector3(0, -2, 4), root + Vector3(wag, -6, -12), root + Vector3(-wag * 1.6, -6, -28), fat * 0.7, 0.8, _color)
		"fin":
			var end := root + Vector3(wag, -4, -13)
			pen.limb(root + Vector3(0, -1, 3), root + Vector3(0, -4, -6), end, fat * 0.7, fat * 0.28, _color)
			for side: float in [-1.0, 1.0]:
				pen.limb(end, end + Vector3(side * 4, 0, -2), end + Vector3(side * 8, 2, -6), 2.4, 1.2, _color)


func _draw_rider(pen: PuppetPen, seat: Vector3) -> void:
	var sway := Vector3(sin(_time * 2.0) * 1.5, 0, 0)
	pen.group(seat, 1.0)
	pen.limb(seat, seat + Vector3(0, 9, -1), seat + Vector3(0, 17, 0) + sway, 6.5, 7.0, _color)
	var head := seat + Vector3(0, 28, 1) + sway * 1.6
	pen.ball(head, Vector3(8.5, 8.0, 8.0), _belly)
	eye(pen, head, Vector3(0, 0.5, 7.4), Vector2(3.6, 4.0), _eyes)
	var push := _lunge()
	for side: float in [-1.0, 1.0]:
		var from := seat + Vector3(side * 6.5, 16, 0) + sway
		var hand := from + Vector3(side * 7, -13 + push * 10, 4 + push * 16)
		pen.group(from, 4.0 if pen.depth_of(from) > -4.0 else -8.0)
		pen.limb(from, from + Vector3(side * 9, -4, 0), hand, 3.0, 2.4, _color)
		pen.ball(hand, Vector3.ONE * 3.4, _belly)


func _draw_beast_head(pen: PuppetPen, chest: Vector3, fat: float, bob: float) -> void:
	var big := _n("head")
	var snout := _n("snout")
	var neck := _n("neck")
	var bite := _bite()
	var low := -3.0 if moving and neck < 4.0 else 0.0
	var center := chest + Vector3(0, fat * 0.35 + neck + big * 0.35 + low + bob * 0.2, fat * 0.45 + big * 0.55 + neck * 0.35)
	var face: Color = _card.get("face", _card["color"])
	pen.group(center, 1.0)
	if neck > 2.0:
		pen.limb(chest + Vector3(0, fat * 0.2, 0), (chest + center) / 2 + Vector3(0, 0, 1), center, fat * 0.72, big * 0.62, _color)
	if _card.has("mane"):
		var mane: Color = _card["mane"]
		for i in 4:
			var at := center.lerp(chest + Vector3(0, fat * 0.8, -fat * 0.3), i / 3.6) + Vector3(0, big * 0.75, -big * 0.55)
			pen.limb(at, at + Vector3(0, 2, -2), at + Vector3(0, 1.0, -5.5 - effort() * 3), big * 0.42, 1.0, mane)
	_draw_beast_ears(pen, center, big)
	var nose_at := center + Vector3(0, -big * 0.28, big * 0.7 + snout)
	if cos(_yaw) < 0.0:
		_draw_snout(pen, center, nose_at, big, 1.0)  # what shows behind the head; over it, below
	pen.ball(center, Vector3(big, big * 0.94, big * 0.98), face)
	if bite > 0.05:
		var jaw := center + Vector3(0, -big * 0.4 - bite * big * 0.5, big * 0.55 + snout * 0.6)
		pen.limb(center + Vector3(0, -big * 0.35, big * 0.2), (center + jaw) / 2, jaw, big * 0.42, big * 0.3, _belly)
		if pen.depth_of(Vector3.BACK) > -0.4:
			pen.on_surface(center, Vector3(0, -big * 0.55 - bite * 1.5, big * 0.75 + snout * 0.5), Vector2(big * 0.34, big * 0.34 * bite), Color("7a1f30"))
	var ahead := smoothstep(-0.45, 0.0, cos(_yaw))
	if ahead > 0.0:
		_draw_snout(pen, center, nose_at, big, ahead)
		pen.on_surface(nose_at, Vector3(0, big * 0.12, big * 0.3), Vector2(big * 0.24, big * 0.18), _card.get("nose", PuppetPen.INK), 0.0, _card.has("nose"))
	for side: float in [-1.0, 1.0]:
		eye(pen, center, Vector3(side * big * 0.5, big * 0.28, big * 0.72), Vector2(big * 0.24, big * 0.32), _eyes)
	if _card.get("tusks", false):
		for side: float in [-1.0, 1.0]:
			var root := center + Vector3(side * big * 0.4, -big * 0.42, big * 0.6 + snout * 0.6)
			var seen := pen.shows(root - center, -4.0, 0.0)
			if seen > 0.0:
				pen.limb(root, root + Vector3(side * 2.4, 0.4, 1), root + Vector3(side * 2.6, 4.4, 1), 2.0 * seen, 1.3 * seen, PuppetPen.INK, false, false)
				pen.limb(root, root + Vector3(side * 2.4, 0.4, 1), root + Vector3(side * 2.6, 4.4, 1), 1.2 * seen, 0.5 * seen, Color("fff4d6"), false, false)
	if _card.has("goatee"):
		var chin := nose_at + Vector3(0, -big * 0.3, -2)
		pen.limb(chin, chin + Vector3(0, -3, 0), chin + Vector3(0, -6, -1), 1.8, 0.5, _card["goatee"])
	if _card.has("horns"):
		_draw_horns(pen, center, big, String(_card["horns"]), _card["horn_color"])


## [param share]: how thick, from 0 to 1.
func _draw_snout(pen: PuppetPen, center: Vector3, nose_at: Vector3, big: float, share: float) -> void:
	pen.limb(center + Vector3(0, -big * 0.2, big * 0.35), center + Vector3(0, -big * 0.2, big * 0.7), nose_at, big * 0.52 * share, big * 0.38 * share, _card["face"] if _card.has("face") else _belly)


func _draw_beast_ears(pen: PuppetPen, center: Vector3, big: float) -> void:
	var twitch := maxf(0.0, sin((_time + _seed) * 1.7) - 0.9) * 12.0
	for side: float in [-1.0, 1.0]:
		var root := center + Vector3(side * big * 0.55, big * 0.7, -big * 0.15)
		match _card.get("ears", ""):
			"pointy": pen.limb(root, root + Vector3(side * 1.2, big * 0.4, 0), root + Vector3(side * (1.6 + twitch), big * 0.95, -effort() * 3), big * 0.36, 0.6, _color)
			"round": pen.ball(root + Vector3(side * 1.0, big * 0.12, 0), Vector3(big * 0.32, big * 0.34, big * 0.2), _color)
			"leaf": pen.limb(root, root + Vector3(side * 4, 1, -1), root + Vector3(side * big * 1.1, big * 0.2 + twitch, -2), big * 0.26, 0.6, _color)
			"hare": pen.limb(root, root + Vector3(side * 1, big * 1.0, -1), root + Vector3(side * (2 + twitch), big * 1.9, -3 - effort() * 7), big * 0.28, big * 0.2, _color)


static func _draw_horns(pen: PuppetPen, center: Vector3, big: float, kind: String, color: Color) -> void:
	for side: float in [-1.0, 1.0]:
		var root := center + Vector3(side * big * 0.36, big * 0.8, -big * 0.1)
		if kind == "antlers":
			pen.limb(root, root + Vector3(side * 6, 5, -1), root + Vector3(side * 6, 14, 0), 1.6, 0.8, color)
			pen.limb(root + Vector3(side * 4.2, 6, 0), root + Vector3(side * 8, 7, 1), root + Vector3(side * 11, 11, 2), 1.3, 0.7, color)
		else:
			pen.limb(root, root + Vector3(side * 3, 11, -6), root + Vector3(side * 8, 2, -9), 2.7, 0.9, color)


# --- With wings --------------------------------------------------------------------------

func _bird(pen: PuppetPen) -> void:
	var fat := _n("fat")
	var wing := _n("wing")
	var push := _lunge()
	var beat := (_time + _seed) * (13.0 if moving else 9.0) * clampf(20.0 / wing, 0.45, 1.2)
	var dead := action.kind == UnitAction.Kind.DEATH
	var flap := sin(beat) if not dead else -0.6
	var high := (_n("high") - flap * 2.2 if not dead else 3.0) + fat - minf(push, 0.0) * 5.0 - maxf(push, 0.0) * 4.0
	var center := Vector3(0, high, push * 12.0)
	var wing_color: Color = _card["wing_color"]
	pen.contact(Vector2(0, 0.5), Vector2(fat * 1.5, fat * 0.6), 0.3)
	for side: float in [-1.0, 1.0]:
		var root := center + Vector3(side * fat * 0.6, fat * 0.35, -1)
		var elbow := root + Vector3(side * wing * 0.5, wing * (0.2 + flap * 0.45), -wing * 0.1)
		# The tip comes after the elbow: the wing bends like a rubber sheet.
		var tip := root + Vector3(side * wing * (1.0 - absf(flap) * 0.12), wing * 0.62 * sin(beat - 0.9) if not dead else -wing * 0.2, -wing * 0.3)
		pen.group(root, 1.0 if pen.depth_of(root - center) > 0.5 else -2.0)
		for i in 3:
			var from := root.lerp(elbow, i * 0.38)
			var end := root.lerp(tip, 1.0 - i * 0.3) + Vector3(0, -wing * 0.18 * i, -wing * 0.18 * i)
			pen.limb(from, from.lerp(end, 0.5) + Vector3(0, wing * 0.13, 0), end, fat * 0.52, fat * 0.16, wing_color)
	pen.group(center)
	pen.is_the_body()
	if _card.get("tail", false):
		pen.limb(center, center + Vector3(0, -4, -fat * 2.0), center + Vector3(sin(beat * 0.5) * 6, 2, -fat * 3.4), fat * 0.7, 1.0, _color)
	else:
		pen.limb(center, center + Vector3(0, 0, -fat), center + Vector3(0, 1.5, -fat * 2.0), fat * 0.5, fat * 0.3, wing_color)
	pen.ball(center, Vector3(fat, fat * 0.96, fat * 1.15), _color)
	var head := center + Vector3(0, fat * 0.85, fat * 0.95)
	pen.group(head, 1.0)
	var big := fat * 0.86
	for side: float in [-1.0, 1.0]:
		var root := head + Vector3(side * big * 0.55, big * 0.6, 0)
		match _card.get("ears", ""):
			"pointy": pen.limb(root, root + Vector3(side, big * 0.5, 0), root + Vector3(side * 2, big * 1.3, 0), big * 0.42, 0.5, _color)
			"horns": pen.limb(root, root + Vector3(side * 2, 6, -3), root + Vector3(side * 3, 8, -10), 2.6, 0.6, Color("f3e2b8"))
	if cos(_yaw) < 0.0:
		_draw_beak(pen, head, big, 1.0)  # what shows behind the head; over it, below
	pen.ball(head, Vector3(big, big * 0.95, big), _color)
	_draw_beak(pen, head, big, smoothstep(-0.45, 0.0, cos(_yaw)))
	if _card.get("fangs", false):
		for side: float in [-1.0, 1.0]:
			pen.on_surface(head, Vector3(side * big * 0.26, -big * 0.55, big * 0.8), Vector2(0.8, 1.7), Color.WHITE)
	for side: float in [-1.0, 1.0]:
		eye(pen, head, Vector3(side * big * 0.46, big * 0.2, big * 0.75), Vector2(big * 0.3, big * 0.36), _eyes)


## [param share]: how thick, from 0 to 1.
func _draw_beak(pen: PuppetPen, head: Vector3, big: float, share: float) -> void:
	if share <= 0.0 or not _card.has("beak"):
		return
	var beak: Color = _card["beak"]
	var bite := _bite()
	var root := head + Vector3(0, -big * 0.15, big * 0.7)
	pen.limb(root + Vector3(0, -bite * 1.5, 0), root + Vector3(0, -1 - bite * 2, big * 0.5), root + Vector3(0, -1.5 - bite * big * 0.6, big * 0.9), big * 0.3 * share, 0.6 * share, beak.darkened(0.2))
	pen.limb(root, root + Vector3(0, 0.6, big * 0.6), root + Vector3(0, -big * 0.2 + bite * 2.0, big * 1.25), big * 0.4 * share, 0.7 * share, beak)


# --- Without legs ---------------------------------------------------------------------------

func _serpent(pen: PuppetPen) -> void:
	var fat := _n("fat")
	var links := int(_n("links"))
	var gap := _n("step")
	var rear := _n("rear")
	var big := _n("head")
	var push := _lunge()
	var wave := _cycle() if moving else (_time + _seed) * 1.6
	if action.kind == UnitAction.Kind.DEATH:
		wave = _seed
		rear *= 1.0 - action.progress(UnitAction.Kind.DEATH)
	pen.contact(Vector2(0, 0.5), pen.flat_radii(Vector3(gap * 2.6, 1, gap * links * 0.5)))
	var last := Vector3.ZERO
	# From the neck back: rings of the body that follow each other round.
	for i in links:
		var t := i / float(links - 1)
		var at := Vector3(sin(wave - i * 0.95) * gap * lerpf(0.5, 1.5, minf(t * 2.0, 1.0)), fat * lerpf(1.0, 0.45, t), gap * (links * 0.32 - i))
		var thick := fat * lerpf(1.0, 0.32, t * t)
		if i > 0:
			pen.group((at + last) / 2, -t)
			pen.limb(last, (last + at) / 2 + Vector3(0, 1.0, 0), at, fat * lerpf(1.0, 0.32, pow((i - 1) / float(links - 1), 2)), thick, _color)
			if _card.has("crest"):
				var spine := (last + at) / 2 + Vector3(0, thick, 0)
				pen.limb(spine, spine + Vector3(0, 3, -1), spine + Vector3(0, 6, -4), thick * 0.4, 0.6, _card["crest"])
		last = at
	var chest := Vector3(sin(wave) * gap * 0.5, fat, gap * links * 0.32)
	var sway := Vector3(sin(wave * 0.8) * fat * 0.5, 0, 0)
	var head := chest + Vector3(0, rear * (1.0 - 0.45 * maxf(push, 0.0)) + breath(), fat * 0.5 + push * (rear * 0.55 + 8.0)) + sway
	if _card.has("wings"):
		for side: float in [-1.0, 1.0]:
			var root := chest + Vector3(side * fat * 0.7, rear * 0.35, -2)
			pen.group(root, -3.0)
			for j in 3:
				pen.limb(root, root + Vector3(side * 12, 12 - j * 7, -4), root + Vector3(side * (26 - j * 5), 17 + breath() * 2 - j * 13, -8), 3.6, 1.0, _card["wings"])
	pen.group(chest + Vector3(0, 0, 2), 2.0)
	pen.is_the_body()
	pen.limb(chest, chest + Vector3(0, rear * 0.35, fat * 1.5 - push * 5.0), head, fat, fat * 0.72, _color)
	var belly_seen := smoothstep(0.1, 0.6, cos(_yaw))
	if belly_seen > 0.0:
		pen.limb(chest + Vector3(0, 0, fat * 0.7), chest + Vector3(0, rear * 0.35, fat * 2.1 - push * 5.0), head + Vector3(0, 0, fat * 0.4), fat * 0.5 * belly_seen, fat * 0.36 * belly_seen, _belly, false, false)
	pen.group(head, 4.0)
	var bite := _bite()
	if _card.get("horns", false):
		_draw_horns(pen, head, big * 0.9, "curved", Color("f3e2b8"))
	pen.limb(head + Vector3(0, -bite * big * 0.3, 0), head + Vector3(0, -big * 0.4 - bite * big * 0.5, big * 0.6), head + Vector3(0, -big * 0.35 - bite * big * 0.7, big * 1.1), big * 0.6, big * 0.34, _belly)
	if _card.get("tongue", false) and (bite > 0.1 or fmod(_time + _seed, 2.4) < 0.4) and cos(_yaw) > -0.4:
		var mouth := head + Vector3(0, -big * 0.3, big * 1.2)
		pen.limb(mouth, mouth + Vector3(0, 0, big * 0.4), mouth + Vector3(sin(_time * 20.0) * 2, -big * 0.3, big * 0.9), 0.9, 0.5, Color("e2405a"))
	pen.limb(head, head + Vector3(0, big * 0.12, big * 0.5), head + Vector3(0, -big * 0.05 + bite * 2.0, big * 1.05), big * 0.86, big * 0.52, _color)
	for side: float in [-1.0, 1.0]:
		eye(pen, head, Vector3(side * big * 0.52, big * 0.45, big * 0.62), Vector2(big * 0.26, big * 0.32), _eyes)


func _crawler(pen: PuppetPen) -> void:
	var fat := _n("fat")
	var legs := int(_n("legs"))
	var reach := _n("reach")
	var step := _cycle()
	var push := _lunge()
	var center := Vector3(0, fat * 1.15 + breath() * 0.5 + maxf(push, 0.0) * 3.0, push * 8.0)
	pen.contact(Vector2(0, 0.5), Vector2(reach * 0.8, reach * 0.42))
	for i in legs:
		for side: float in [-1.0, 1.0]:
			var a := lerpf(0.55, 2.5, i / float(legs - 1)) * side
			var phase := step + i * PI + (PI if side > 0.0 else 0.0)
			var raised := maxf(0.0, cos(phase)) * 4.0 if moving else 0.0
			var out := Vector3(sin(a), 0, cos(a))
			var foot := out * reach + Vector3(0, 1.0 + raised, sin(phase) * 3.5 if moving else 0.0)
			pen.group(out * reach * 0.6, -1.0)
			pen.limb(center + out * fat * 0.6, center + out * reach * 0.7 + Vector3(0, fat * 1.1, 0), foot, 2.0, 1.1, _color)
	if _card.get("claws", false):
		for side: float in [-1.0, 1.0]:
			var root := center + Vector3(side * fat * 0.8, 0, fat * 0.5)
			var claw := root + Vector3(side * (6 - maxf(push, 0.0) * 5.0), 4 + sin(_time * 3.0 + side), 7 + push * 9.0)
			pen.group(claw, 3.0)
			pen.limb(root, root + Vector3(side * 7, 0, 2), claw, 2.0, 2.0, _color)
			pen.ball(claw, Vector3(4.6, 4.0, 4.6), _color)
			var open := 0.5 + _bite() * 1.2
			for way: float in [-1.0, 1.0]:
				pen.limb(claw, claw + Vector3(way * 3.0 * open, 4.5, 2), claw + Vector3(way * 1.4 * open, 8.0, 3), 2.2, 0.7, _color)
	pen.group(center)
	if not _card.get("claws", false):
		var belly := center + Vector3(0, fat * 0.35, -fat * 1.2)
		pen.group(belly, 0.5)
		pen.ball(belly, Vector3(fat * 1.15, fat * 1.1, fat * 1.2), _color)
		pen.on_surface(belly, Vector3(0, fat * 0.8, -fat * 0.6), Vector2(fat * 0.4, fat * 0.4), _card["mark"])
		pen.group(center, fat * 1.5 * signf(cos(_yaw)))
	pen.is_the_body()
	pen.ball(center, Vector3(fat * (1.25 if _card.get("claws", false) else 0.82), fat * 0.82, fat * 0.85), _color)
	if _card.get("stalks", false):
		for side: float in [-1.0, 1.0]:
			var root := center + Vector3(side * 3.4, fat * 0.6, fat * 0.4)
			var top := root + Vector3(side * 1.0, 6.0 + breath() * 0.5, 0.5)
			pen.limb(root, root + Vector3(0, 3, 0), top, 1.2, 1.2, _color)
			pen.ball(top, Vector3.ONE * 2.6, _color, false)
			eye(pen, top, Vector3(0, 0.4, 1.6), Vector2(2.3, 2.6), _eyes)
	elif _card.get("many_eyes", false):
		for spot: Vector2 in [Vector2(-0.4, 0.2), Vector2(0.4, 0.2), Vector2(-0.16, 0.58), Vector2(0.16, 0.58)]:
			eye(pen, center, Vector3(spot.x * fat, spot.y * fat, fat * 0.72), Vector2(2.4, 2.8) * (1.0 if spot.y < 0.4 else 0.6), _eyes)


# --- From the other side ------------------------------------------------------------------------

func _wisp(pen: PuppetPen) -> void:
	var fat := _n("fat")
	var push := _lunge()
	var plain: bool = _card.get("plain", false)
	var dead := action.kind == UnitAction.Kind.DEATH
	var high := _n("high") + sin((_time + _seed) * 2.4) * 2.5 if not dead else fat * 0.7
	var center := Vector3(0, high, push * 14.0)
	var core: Color = _card["core"]
	pen.contact(Vector2(0, 0.5), Vector2(fat * 1.3, fat * 0.55), 0.25)
	pen.group(center)
	pen.is_the_body()
	if not plain:
		for i in 3:
			var a := (i - 1) * 0.6
			var flick := sin(_time * (9.0 + i) + i * 2.0) * 2.0
			var root := center + Vector3(sin(a) * fat * 0.6, fat * 0.4, 0)
			pen.limb(root, root + Vector3(flick, fat * 0.8, -effort() * 6), root + Vector3(sin(a) * 4 - flick, fat * (1.7 if i == 1 else 1.1), -effort() * 12), fat * 0.55, 0.5, _color)
		pen.glow(pen.project(center), Vector2.ONE * fat * (3.4 + breath() * 0.3), Color(_color, 0.34))
	pen.ball(center, Vector3.ONE * fat, _color, plain)
	pen.on_surface(center, Vector3(0, -fat * 0.1, fat * 0.8), Vector2(fat * 0.68, fat * 0.66), core)
	for side: float in [-1.0, 1.0]:
		eye(pen, center, Vector3(side * fat * 0.36, 0, fat * 0.9), Vector2(fat * 0.2, fat * 0.32), PuppetPen.INK, PuppetPen.INK)


func _ghost(pen: PuppetPen) -> void:
	var fat := _n("fat")
	var push := _lunge()
	var drift := sin((_time + _seed) * 1.8) * 1.8
	var center := Vector3(0, _n("high") + fat * 2.1 + drift, push * 8.0)
	pen.contact(Vector2(0, 0.5), Vector2(fat * 1.3, fat * 0.5), 0.28)
	pen.group(Vector3.ZERO)
	pen.is_the_body()
	for i in 4:  # rags
		var a := (i - 1.5) / 1.5
		var sway := sin(_time * 3.0 + i * 1.4) * 2.5
		var root := center + Vector3(a * fat * 0.62, -fat * 0.6, 0)
		pen.limb(root, root + Vector3(sway * 0.5, -fat * 0.7, -2 - effort() * 5), root + Vector3(sway, -fat * (1.35 + 0.2 * (i % 2)), -3 - effort() * 11), fat * 0.42, 0.8, _color)
	pen.ball(center, Vector3(fat, fat * 1.25, fat * 0.9), _color)
	var head := center + Vector3(0, fat * 0.75, fat * 0.2)
	pen.ball(head, Vector3(fat * 0.8, fat * 0.8, fat * 0.75), _color, false)
	pen.limb(head + Vector3(0, fat * 0.4, -1), head + Vector3(0, fat * 0.9, -2), head + Vector3(fat * 0.25, fat * 1.5, -fat * 0.6), fat * 0.55, 1.0, _color)
	pen.on_surface(head, Vector3(0, -fat * 0.05, fat * 0.8), Vector2(fat * 0.62, fat * 0.66), Color("2a2344"))
	for side: float in [-1.0, 1.0]:
		pen.on_surface(head, Vector3(side * fat * 0.26, 0, fat * 0.86), Vector2(fat * 0.13, fat * (0.2 if not blinking() else 0.04)), _eyes)
		var from := center + Vector3(side * fat * 0.85, fat * 0.3, 0)
		var hand := from + Vector3(side * 6, -fat * 0.5 + push * 9 + drift, 6 + push * 15)
		pen.group(from, 5.0 if pen.depth_of(from - center) > -4.0 else -8.0)
		pen.limb(from, from + Vector3(side * 7, 0, 0), hand, 3.6, 2.6, _color)
		for claw in 3:
			pen.limb(hand, hand + Vector3((claw - 1) * 2, -2, 2), hand + Vector3((claw - 1) * 3.0, -5, 4), 1.3, 0.5, _belly)


func _horror(pen: PuppetPen) -> void:
	var fat := _n("fat")
	var arms := int(_n("arms"))
	var reach := _n("reach")
	var tall := _n("tall", 1.0)
	var push := _lunge()
	var pulse := 1.0 + breath() * 0.03
	var center := Vector3(0, fat * tall * (0.95 - push * 0.08) + 4.0, push * 6.0)
	pen.contact(Vector2(0, 0.5), Vector2(reach * 0.72, reach * 0.34))
	for i in arms:
		var a := TAU * (i + 0.5) / arms
		var wave := _time * 2.2 + i * 1.7 + _cycle()
		var out := Vector3(sin(a), 0, cos(a))
		var side := Vector3(out.z, 0, -out.x)
		# Those in front rise and fall on whoever is there.
		var strike := push * maxf(0.0, out.z)
		var root := center * Vector3(1, 0.45, 1) + out * fat * 0.6
		var tip := out * reach * (0.85 + strike * 0.5) + side * sin(wave) * reach * 0.18 + Vector3(0, 3.0 + maxf(0.0, sin(wave * 0.7)) * reach * 0.22 - minf(strike, 0.0) * reach * 0.8, 0)
		var bend := (root + tip) / 2 + Vector3(0, reach * (0.24 + 0.1 * sin(wave + 1.0)) - minf(strike, 0.0) * 12.0, 0) - side * sin(wave) * reach * 0.2
		pen.group(out * reach * 0.6, -1.0)
		pen.limb(root, bend, tip, fat * 0.3, 1.4, _color)
	pen.group(center)
	pen.is_the_body()
	pen.ball(center, Vector3(fat * pulse, fat * tall / pulse, fat * 0.95 * pulse), _color)
	pen.on_surface(center, Vector3(0, -fat * tall * 0.4, fat * 0.8), Vector2(fat * 0.62, fat * tall * 0.42), _belly)
	var bite := maxf(_bite(), 0.12)
	pen.on_surface(center, Vector3(0, -fat * tall * 0.3, fat * 0.92), Vector2(fat * 0.42, fat * 0.36 * bite), Color("3a0f2a"), 0.0, true)
	eye(pen, center, Vector3(0, fat * tall * 0.24, fat * 0.92), Vector2(fat * 0.32, fat * 0.36), _eyes)
	for side: float in [-1.0, 1.0]:
		eye(pen, center, Vector3(side * fat * 0.56, fat * tall * 0.4, fat * 0.7), Vector2(fat * 0.17, fat * 0.2), _eyes)
