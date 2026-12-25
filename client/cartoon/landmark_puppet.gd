class_name LandmarkPuppet
extends Puppet
## The buildings that stand alone and are recognised from afar: towers, keeps,
## tents, ruins and the doors of the eight dungeons. The card of each one
## (client/data/landmarks_cartoon.json) says its shape and its colours; here is
## how each shape is drawn.
##
## They are seen from the front, so they are described flat: x to the right and
## y up from the middle of the near edge of what they occupy, in pixels of the
## world (32 = a tile). What is in front of what is said by its layer.
##
## Those that do not move are drawn once and share that drawing; those that do
## (flags, flames, gears) work theirs out at IDLE_FPS, and only on screen.

const CARDS := "res://data/landmarks_cartoon.json"
const VOID := Color("1c1229")  # the dark inside a door

static var _cards := {}
static var _drawings := {}  # art -> Drawing, only of those that do not move

var _card := {}
var _drawing: Drawing  # null if it moves


## A drawing ready for the graphics card, common to all that look the same.
class Drawing extends RefCounted:
	var mesh: ArrayMesh
	var in_world: ShaderMaterial
	var plain: ShaderMaterial
	var shadow: ShaderMaterial


static func cards() -> Dictionary:
	if _cards.is_empty():
		var read: Dictionary = JSON.parse_string(FileAccess.get_file_as_string(CARDS))
		for art: String in read["landmarks"]:
			_cards[art] = painted(read["landmarks"][art])
	return _cards


static func has_card(art: String) -> bool:
	return cards().has(art)


## [param art]: the one of world_objects.json. [param place]: where it stands,
## so that two flags side by side do not wave at once.
func setup(art: String, place := Vector2.ZERO) -> void:
	_card = cards()[art]
	_time = absf(place.x * 0.13 + place.y * 0.07)
	body_size = Vector2(_card["size"][0], _card["size"][1])
	set_process(moves())
	if moves():
		show_pose()
		return
	if not _drawings.has(art):
		_drawings[art] = _draw_once()
	_drawing = _drawings[art]
	material = _drawing.plain
	_mesh = _drawing.mesh
	RenderingServer.canvas_item_set_custom_rect(get_canvas_item(), true, reach())
	queue_redraw()


func _ready() -> void:
	set_process(moves())  # Godot turns it on by itself just before


## Whether anything in it moves.
func moves() -> bool:
	return _card.get("moves", false)


## How high its flame, its window or its door shines, in pixels.
func light_height() -> float:
	return _card.get("light_height", body_size.y * 0.3)


func cast_shadow_in(layer: Node, body: Node2D = self) -> void:
	shadow = PuppetShadow.new()
	shadow.owner_node = body
	layer.add_child(shadow)
	if _drawing == null:
		shadow.show_shape(_pen, reach())
		material.set_shader_parameter("in_world", true)
		return
	material = _drawing.in_world
	shadow.material = _drawing.shadow
	shadow.show_mesh(_mesh, reach())


func build(pen: PuppetPen) -> void:
	call("_" + String(_card["shape"]), pen)


func _draw_once() -> Drawing:
	pose()
	var made := Drawing.new()
	made.mesh = PuppetPen.mesh_for(_pen.part_count())
	made.plain = _material_with_pose()
	made.in_world = _material_with_pose()
	made.in_world.set_shader_parameter("in_world", true)
	made.shadow = _material_with_pose()
	made.shadow.set_shader_parameter("is_shadow", true)
	made.shadow.set_shader_parameter("cast", SHADOW_CAST)
	return made


func _material_with_pose() -> ShaderMaterial:
	var made := ShaderMaterial.new()
	made.shader = PuppetPen.SHADER
	_pen.show_on(made)
	return made


# --- Tools ------------------------------------------------------------------

func _color(field: String) -> Color:
	return _card[field]


## The same colour on the side where the sun does not reach.
static func _shade(color: Color) -> Color:
	return Color(color.r * 0.82, color.g * 0.74, color.b * 0.83, color.a)


## From -1 to 1 and back.
func _wave(speed: float, start := 0.0) -> float:
	return sin(_time * speed + start)


## What comes next shares an outline and goes in front of the lower layers.
func _layer(pen: PuppetPen, order: float) -> void:
	pen.group(Vector3.ZERO, order)


func _box(pen: PuppetPen, left: float, bottom: float, right: float, top: float, color: Color, corner := 2.5, outlined := true) -> void:
	pen.slab(Vector3(left, bottom, 0), Vector3(left, top, 0), Vector3(right, top, 0), corner, color, outlined)


## A straight plank between two points.
func _plank(pen: PuppetPen, from: Vector2, to: Vector2, half: float, color: Color, outlined := true) -> void:
	var side := (to - from).normalized().orthogonal() * half
	var a := from - side
	var b := from + side
	var c := to + side
	pen.slab(Vector3(a.x, a.y, 0), Vector3(b.x, b.y, 0), Vector3(c.x, c.y, 0), minf(1.5, half * 0.8), color, outlined)


func _disc(pen: PuppetPen, x: float, y: float, wide: float, tall: float, color: Color, outlined := true, shaded := false) -> void:
	pen.ellipse(Vector2(x, -y), Vector2(wide, tall), color, 0.0, shaded, outlined)


## A curve with round ends, from thick to thin.
func _stroke(pen: PuppetPen, from: Vector2, bend: Vector2, to: Vector2, start: float, end: float, color: Color, outlined := true, shaded := false) -> void:
	pen.flat_limb(Vector2(from.x, -from.y), Vector2(bend.x, -bend.y), Vector2(to.x, -to.y), start, end, color, shaded, outlined)


## A thin line over what there is.
func _mark(pen: PuppetPen, from: Vector2, to: Vector2, width: float, color: Color) -> void:
	_stroke(pen, from, (from + to) / 2.0, to, width, width, color, false)


## The pen has no triangles: it is a rhombus, and whoever asks for one hides its
## lower half behind a wall. Its outline is widened because the slope thins it.
func _triangle(pen: PuppetPen, x: float, y: float, half: float, tall: float, color: Color, outlined := true) -> void:
	var line := pen.line
	pen.line = line / maxf(0.4, sin(2.0 * atan(half / absf(tall))))
	pen.slab(Vector3(x - half, y, 0), Vector3(x, y + tall, 0), Vector3(x + half, y, 0), 2.0, color, outlined)
	pen.line = line


## The same, for a roof so tall that its lower half would come out under the
## wall: two halves that lean on each other and reach only half as low.
func _tall_triangle(pen: PuppetPen, half: float, y: float, tall: float, color: Color) -> void:
	var line := pen.line
	pen.line = line / maxf(0.4, sin(2.0 * atan(half / tall)))
	for side: float in [-1, 1]:
		pen.slab(Vector3(side * half, y, 0), Vector3(0, y + tall, 0), Vector3(-side * half * 0.5, y + tall * 0.5, 0), 2.0, color)
	pen.line = line


## A circle so big that the corners of a single ellipse would show.
func _wheel(pen: PuppetPen, x: float, y: float, radius: float, color: Color, outlined := true) -> void:
	for turn: float in [0.0, PI / 24.0]:
		pen.ellipse(Vector2(x, -y), Vector2(radius, radius), color, turn, false, outlined)


## Pointed roof of a tower, from its back to its eaves. The tower goes in
## [param order] and hides the lower half.
func _spire(pen: PuppetPen, x: float, y: float, half: float, tall: float, order: float) -> void:
	var roof := _color("roof")
	_layer(pen, order - 1.0)
	_triangle(pen, x, y + 3, half, tall - 3, roof)
	_stroke(pen, Vector2(x + half * 0.55, y), Vector2(x + half * 0.3, y + tall * 0.42), Vector2(x + 0.5, y + tall * 0.9), half * 0.36, 0.3, _shade(roof), false)
	_mark(pen, Vector2(x - half * 0.55, y + tall * 0.18), Vector2(x - half * 0.2, y + tall * 0.68), 1.3, _color("roof_light"))
	_layer(pen, order + 0.5)
	_stroke(pen, Vector2(x - half, y + 1), Vector2(x, y - half * 0.3), Vector2(x + half, y + 1), 3.6, 3.6, _color("trim"))
	_disc(pen, x, y + tall + 1, 3.0, 3.0, _color("trim"))


## A row of battlements between two points.
func _battlements(pen: PuppetPen, left: float, right: float, y: float, count: int, tall: float, color: Color) -> void:
	var step := (right - left) / (count * 2 - 1)
	for i in count:
		_box(pen, left + step * i * 2, y - 3, left + step * (i * 2 + 1), y + tall, color, 1.5)


## A few stones here and there: enough to know what the wall is made of.
func _stones(pen: PuppetPen, places: Array, color: Color) -> void:
	for place: Array in places:
		_box(pen, place[0], place[1], place[0] + 9.0, place[1] + 4.5, color, 1.6, false)


## The shape of a door: round or pointed.
func _arch(pen: PuppetPen, x: float, y: float, half: float, tall: float, color: Color, pointed := false, outlined := true) -> void:
	var tip := half * (1.2 if pointed else 1.0)
	_box(pen, x - half, y, x + half, y + tall - tip + 0.5, color, 0.8, outlined)
	if pointed:
		_triangle(pen, x, y + tall - tip, half, tip, color, outlined)
	else:
		_disc(pen, x, y + tall - tip, half, half, color, outlined)


## The way in: a frame, the dark, and the light at the end that calls you.
func _way_in(pen: PuppetPen, half: float, tall: float, frame: Color, pointed := false, x := 0.0) -> void:
	_arch(pen, x, -1, half + 6, tall + 6, frame, pointed)
	_inside(pen, half, tall, pointed, x)


func _inside(pen: PuppetPen, half: float, tall: float, pointed := false, x := 0.0) -> void:
	_arch(pen, x, 0, half, tall, VOID, pointed)
	if _card.has("glow"):
		var glow := _color("glow")
		var pulse := 1.0 + 0.05 * _wave(2.2)
		_arch(pen, x, 0, half * 0.72 * pulse, tall * 0.76 * pulse, VOID.lerp(glow, 0.42), pointed, false)
		_arch(pen, x, 0, half * 0.44 * pulse, tall * 0.52 * pulse, VOID.lerp(glow, 0.95), pointed, false)
		pen.glow(Vector2(x, -tall * 0.35), Vector2(half * 2.1, tall * 0.85) * pulse, Color(glow, 0.3))


func _wooden_door(pen: PuppetPen, x: float, half: float, tall: float, frame: Color) -> void:
	var wood := _color("wood")
	_arch(pen, x, -1, half + 4, tall + 4, frame)
	_arch(pen, x, 0, half, tall, wood)
	for side: float in [-0.35, 0.35]:
		_mark(pen, Vector2(x + side * half, 2), Vector2(x + side * half, tall * 0.86), 0.7, _shade(_shade(wood)))
	for y: float in [0.25, 0.62]:
		_mark(pen, Vector2(x - half + 1.5, tall * y), Vector2(x + half - 1.5, tall * y), 1.5, PuppetPen.INK)
	_disc(pen, x + half * 0.55, tall * 0.44, 1.7, 1.7, _color("trim"), false)


func _slit(pen: PuppetPen, x: float, y: float, tall := 13.0) -> void:
	_stroke(pen, Vector2(x, y), Vector2(x, y + tall / 2), Vector2(x, y + tall), 2.4, 2.4, VOID, false)


## A flag on its pole, waving to the right.
func _flag(pen: PuppetPen, x: float, y: float, tall: float, cloth: Color) -> void:
	_stroke(pen, Vector2(x, y), Vector2(x, y + tall / 2), Vector2(x, y + tall), 1.3, 1.1, _color("trim"))
	var top := y + tall - 6
	var lift := _wave(5.0)
	_stroke(pen, Vector2(x + 5, top), Vector2(x + 13, top + 5 * lift), Vector2(x + 25, top - 3 * lift), 5.0, 1.0, cloth, true, true)


## A tongue of fire that trembles.
func _flame(pen: PuppetPen, x: float, y: float, tall: float, color: Color) -> void:
	var way := _wave(9.0, x) * tall * 0.12
	var high := tall * (1.0 + 0.1 * _wave(13.0, x * 2.0))
	_stroke(pen, Vector2(x, y + tall * 0.25), Vector2(x - way, y + high * 0.5), Vector2(x + way, y + high), tall * 0.27, 0.4, color)
	_stroke(pen, Vector2(x, y + tall * 0.2), Vector2(x, y + high * 0.35), Vector2(x + way * 0.5, y + high * 0.6), tall * 0.14, 0.3, color.lerp(Color.WHITE, 0.7), false)


func _ivy(pen: PuppetPen, places: Array) -> void:
	var leaf := _color("leaf")
	for place: Array in places:
		_disc(pen, place[0], place[1], place[2] * 1.25, place[2] * 1.05, leaf)
	for place: Array in places:
		pen.ellipse(Vector2(place[0] - place[2] * 0.4, -place[1] - place[2] * 0.4), Vector2(place[2] * 0.45, place[2] * 0.25), leaf.lightened(0.22), -0.5)


## Fallen stones, each one [x, y, radius].
func _rubble(pen: PuppetPen, stones: Array, color: Color) -> void:
	for stone: Array in stones:
		_disc(pen, stone[0], stone[1], stone[2], stone[2] * 0.75, color, true, true)


## The sign of each faction: a ring crossed by a bar, or a tear in the cloth.
func _emblem(pen: PuppetPen, x: float, y: float, radius: float) -> void:
	var sign_color := _color("emblem")
	if _card["faction"] == "seal":
		_disc(pen, x, y, radius, radius, sign_color, false)
		_disc(pen, x, y, radius * 0.66, radius * 0.66, _color("cloth"), false)
		_mark(pen, Vector2(x - radius * 0.8, y), Vector2(x + radius * 0.8, y), radius * 0.14, sign_color)
		_disc(pen, x, y, radius * 0.32, radius * 0.32, _color("trim"), false)
	else:
		_stroke(pen, Vector2(x + radius * 0.3, y + radius * 1.25), Vector2(x - radius * 0.5, y + radius * 0.5), Vector2(x + radius * 0.1, y), 0.4, radius * 0.38, sign_color, false)
		_stroke(pen, Vector2(x - radius * 0.1, y), Vector2(x + radius * 0.5, y - radius * 0.5), Vector2(x - radius * 0.3, y - radius * 1.25), radius * 0.38, 0.4, sign_color, false)


# --- Towers and walls -------------------------------------------------------

func _watchtower(pen: PuppetPen) -> void:
	pen.contact(Vector2(0, -4), Vector2(38, 12))
	var wood := _color("wood")
	var dark := _shade(wood)
	_layer(pen, -3)
	for side: float in [-1, 1]:
		_plank(pen, Vector2(side * 14, 9), Vector2(side * 10, 72), 2.2, _shade(dark))
	_layer(pen, -2)
	_plank(pen, Vector2(-25, 12), Vector2(19, 40), 1.8, dark)
	_plank(pen, Vector2(25, 12), Vector2(-19, 40), 1.8, dark)
	_plank(pen, Vector2(-21, 42), Vector2(17, 68), 1.8, dark)
	_plank(pen, Vector2(21, 42), Vector2(-17, 68), 1.8, dark)
	_layer(pen, -1)
	for side: float in [-1, 1]:
		_plank(pen, Vector2(side * 28, -1), Vector2(side * 19, 74), 3.2, wood)
	_layer(pen, 0)
	for side: float in [-1, 1]:
		_plank(pen, Vector2(side * 7, -4), Vector2(side * 5, 78), 1.4, _color("ladder"))
	for i in 7:
		_mark(pen, Vector2(-6, 4 + i * 10), Vector2(6, 4 + i * 10), 1.4, _color("ladder"))
	# The box up there, open on all sides, with its railing.
	_layer(pen, 1)
	_box(pen, -25, 78, 25, 114, VOID)
	for side: float in [-1, 1]:
		_box(pen, side * 23 - 3, 78, side * 23 + 3, 114, wood, 1.0)
	_layer(pen, 0.5)
	_triangle(pen, 0, 114, 35, 32, _color("roof"))
	_stroke(pen, Vector2(20, 113), Vector2(11, 124), Vector2(1, 143), 12.0, 0.4, _shade(_color("roof")), false)
	for x: float in [-22, -10]:
		_mark(pen, Vector2(x, 116), Vector2(x * 0.5, 129), 1.2, _color("roof_light"))
	_layer(pen, 2)
	_stroke(pen, Vector2(-37, 113), Vector2(0, 105), Vector2(37, 113), 3.4, 3.4, _color("trim"))
	_box(pen, -30, 74, 30, 94, wood)
	_box(pen, -30, 74, 30, 79, dark, 1.0, false)
	for x: float in [-15, 0, 15]:
		_mark(pen, Vector2(x, 80), Vector2(x, 92), 0.8, _shade(dark))


func _keep(pen: PuppetPen) -> void:
	pen.contact(Vector2(0, -8), Vector2(92, 20))
	var stone := _color("stone")
	var dark := _shade(stone)
	var cloth := _color("cloth")
	# The great tower at the back.
	_layer(pen, -6)
	_flag(pen, 0, 150, 40, cloth)
	_layer(pen, -5)
	_box(pen, -30, 60, 30, 146, stone)
	_battlements(pen, -34, 34, 146, 4, 10, stone)
	_box(pen, -34, 136, 34, 147, stone)
	_box(pen, 14, 62, 30, 135, dark, 2.0, false)
	for x: float in [-10, 10]:
		_arch(pen, x, 116, 4, 14, _color("window"), false, false)
	# The wall, with the gate.
	_layer(pen, -3)
	_box(pen, -56, 0, 56, 96, stone)
	_battlements(pen, -36, 36, 96, 4, 10, stone)
	_box(pen, -38, 88, 38, 97, _color("light"), 1.0, false)
	_box(pen, -38, 84, 38, 88, dark, 1.0, false)
	_stones(pen, [[-28, 72], [18, 76], [-5, 66], [-34, 12], [26, 10]], dark)
	_layer(pen, -2)
	_wooden_door(pen, 0, 17, 50, _color("light"))
	for side: float in [-1, 1]:
		var x := side * 58
		_spire(pen, x, 118, 25, 56, 0)
		_layer(pen, 0)
		_disc(pen, x, 4, 21, 7, stone)
		_box(pen, x - 21, 4, x + 21, 118, stone, 1.0)
		_box(pen, x + 9, 3, x + 21, 116, dark, 1.0, false)
		_layer(pen, 0.2)
		_arch(pen, x, 88, 5, 17, _color("window"))
		# The banner hangs from its bar and ends in a point.
		_layer(pen, 1)
		_triangle(pen, x, 41, 11, -11, cloth)
		_box(pen, x - 11, 40, x + 11, 80, cloth, 1.0)
		_plank(pen, Vector2(x - 14, 80), Vector2(x + 14, 80), 1.8, _color("trim"))
		_emblem(pen, x, 59, 8)


## The way through has to stay empty: the arch is a thick curve on two pillars.
func _gate(pen: PuppetPen) -> void:
	var stone := _color("stone")
	var dark := _shade(stone)
	for side: float in [-1, 1]:
		pen.contact(Vector2(side * 38, -3), Vector2(17, 7))
	# The portcullis, all the way up: only its points show.
	_layer(pen, -2)
	for i in 5:
		var x := (i - 2) * 10.0
		_stroke(pen, Vector2(x, 88), Vector2(x, 80), Vector2(x, 71 - absf(x) * 0.25), 2.0, 0.6, _color("iron"))
	_layer(pen, 0)
	_battlements(pen, -52, 52, 108, 5, 11, stone)
	_box(pen, -50, 84, 50, 109, stone)
	for side: float in [-1, 1]:
		_stroke(pen, Vector2(side * 39, 58), Vector2(side * 37, 86), Vector2(0, 89), 11.0, 9.0, stone)
		_box(pen, side * 38.5 - 11.5, 0, side * 38.5 + 11.5, 100, stone)
	_box(pen, 40, 8, 50, 100, dark, 1.0, false)
	_box(pen, -31, 2, -27.5, 62, dark, 1.0, false)
	_box(pen, -50, 101, 50, 108, _color("light"), 1.0, false)
	_stones(pen, [[-45, 26], [-41, 74], [29, 40], [-20, 91], [14, 92], [29, 82]], dark)
	_layer(pen, 1)
	for side: float in [-1, 1]:
		_box(pen, side * 38.5 - 14, -1, side * 38.5 + 14, 9, _color("light"))
	_box(pen, -8, 79, 8, 98, _color("light"), 3.0)


func _tower_round(pen: PuppetPen) -> void:
	pen.contact(Vector2(0, -8), Vector2(56, 17))
	var stone := _color("stone")
	var dark := _shade(stone)
	_layer(pen, -1)
	_disc(pen, 0, 7, 44, 13, stone)
	_box(pen, -40, 6, 40, 150, stone, 1.0)
	_box(pen, 18, 4, 40, 148, dark, 1.0, false)
	_stones(pen, [[-32, 122], [-14, 104], [4, 128], [-34, 78], [-22, 70], [6, 74], [-34, 22], [6, 60]], dark)
	_layer(pen, 0)
	_stroke(pen, Vector2(-40, 14), Vector2(0, 2), Vector2(40, 14), 4.0, 4.0, _color("light"))
	_stroke(pen, Vector2(-40, 96), Vector2(0, 84), Vector2(40, 96), 2.6, 2.6, _color("light"))
	# The top: the far battlements, the floor and the near ones, in a ring.
	_layer(pen, 1)
	for i in 4:
		var x := (i - 1.5) * 21.0
		_box(pen, x - 6, 164, x + 6, 184 - absf(x) * 0.12, dark, 1.5)
	_disc(pen, 0, 164, 47, 13, _shade(dark))
	_layer(pen, 2)
	_stroke(pen, Vector2(-40, 158), Vector2(0, 138), Vector2(40, 158), 9.0, 9.0, stone)
	for i in 5:
		var x := (i - 2) * 20.0
		var y := 157 + absf(x) * 0.22
		_box(pen, x - 6.5, y - 6, x + 6.5, y + 11, stone, 1.5)
	_stroke(pen, Vector2(8, 142), Vector2(28, 145), Vector2(42, 156), 1.0, 6.0, dark, false)
	_layer(pen, 3)
	_slit(pen, 0, 108)
	_slit(pen, -22, 40)
	_wooden_door(pen, 0, 15, 46, _color("light"))


func _tower_square(pen: PuppetPen) -> void:
	pen.contact(Vector2(0, -8), Vector2(58, 17))
	var stone := _color("stone")
	var dark := _shade(stone)
	_layer(pen, -1)
	_box(pen, -38, 0, 38, 162, stone)
	_box(pen, 20, 2, 38, 160, dark, 1.0, false)
	_stones(pen, [[-16, 128], [4, 116], [-20, 78], [6, 70], [-26, 60]], dark)
	# Big stones on the corners, one long and one short.
	_layer(pen, 0)
	for i in 6:
		var long := 13.0 if i % 2 == 0 else 8.0
		_box(pen, -41, 14 + i * 23, -41 + long, 26 + i * 23, _color("light"))
		_box(pen, 41 - long, 14 + i * 23, 41, 26 + i * 23, _color("light"))
	_box(pen, -45, -1, 45, 10, stone)
	_layer(pen, 1)
	for x: float in [-33, -11, 11, 33]:
		_stroke(pen, Vector2(x, 146), Vector2(x, 152), Vector2(x, 160), 2.5, 5.0, dark)
	_layer(pen, 2)
	_battlements(pen, -38, 38, 176, 4, 18, dark)
	_layer(pen, 3)
	_box(pen, -48, 157, 48, 176, stone)
	_battlements(pen, -48, 48, 176, 5, 11, stone)
	_box(pen, -47, 170, 47, 175, _color("light"), 1.0, false)
	_layer(pen, 4)
	_slit(pen, 0, 128, 16)
	_slit(pen, 0, 86, 16)
	_wooden_door(pen, 0, 15, 46, _color("light"))


func _tent(pen: PuppetPen) -> void:
	pen.contact(Vector2(0, -6), Vector2(72, 18))
	var cloth := _color("cloth")
	var pale := _color("stripe")
	_layer(pen, -3)
	for side: float in [-1, 1]:
		_stroke(pen, Vector2(side * 52, 46), Vector2(side * 66, 24), Vector2(side * 73, 3), 1.0, 1.0, _color("rope"))
		_stroke(pen, Vector2(side * 72, -2), Vector2(side * 73, 2), Vector2(side * 75, 7), 1.8, 1.8, _color("wood"))
	_flag(pen, 0, 108, 30, cloth)
	# The roof: stripes that meet at the top.
	_layer(pen, -2)
	_tall_triangle(pen, 64, 46, 68, cloth)
	for x: float in [-34, 0, 34]:
		_stroke(pen, Vector2(x, 44), Vector2(x * 0.5, 78), Vector2(0, 111), 8.0, 0.3, pale, false)
	_stroke(pen, Vector2(48, 45), Vector2(25, 75), Vector2(1, 110), 6.0, 0.3, _shade(cloth), false)
	_layer(pen, -1)
	_box(pen, -55, 0, 55, 48, cloth, 4.0)
	for x: float in [-41, 41]:
		_box(pen, x - 7, 1, x + 7, 48, pale, 2.0, false)
	_box(pen, 48, 1, 55, 46, _shade(cloth), 2.0, false)
	# The way in: dark, with the cloth tied back on both sides.
	_layer(pen, 0)
	_box(pen, -19, 0, 19, 46, VOID, 1.0)
	_layer(pen, 1)
	for side: float in [-1, 1]:
		_stroke(pen, Vector2(side * 6, 50), Vector2(side * 24, 42), Vector2(side * 24, 22), 4.0, 5.0, pale)
		_stroke(pen, Vector2(side * 24, 20), Vector2(side * 22, 10), Vector2(side * 25, 5), 3.0, 6.0, pale)
		_disc(pen, side * 24, 21, 5.0, 2.6, _color("trim"))
	_layer(pen, 2)
	for i in 9:
		var x := (i - 4) * 14.2
		_disc(pen, x, 45, 7.4, 8.0, pale if i % 2 == 0 else cloth)
	_layer(pen, 3)
	_plank(pen, Vector2(-65, 49), Vector2(65, 49), 2.6, _color("trim"))
	_layer(pen, 4)
	_disc(pen, 0, 66, 13, 13, _color("trim"))
	_disc(pen, 0, 66, 11, 11, cloth, false)
	_emblem(pen, 0, 66, 8.0)


# --- Ruins ------------------------------------------------------------------

func _ruin_house(pen: PuppetPen) -> void:
	pen.contact(Vector2(0, -8), Vector2(90, 20))
	var stone := _color("stone")
	var dark := _shade(stone)
	# The far wall, seen where the near one has fallen.
	_layer(pen, -4)
	_box(pen, -30, 4, 66, 52, _shade(dark))
	_box(pen, 2, 40, 26, 64, _shade(dark))
	_layer(pen, -3)
	_plank(pen, Vector2(-34, 88), Vector2(52, 14), 4.0, _color("wood"))
	_plank(pen, Vector2(64, 66), Vector2(8, 8), 3.6, _shade(_color("wood")))
	# The near wall: a gable on the left, steps going down to the right.
	_layer(pen, -1)
	for step: Array in [[-78, -58, 74], [-60, -38, 98], [-42, -22, 84], [-26, -14, 60]]:
		_box(pen, step[0], 0, step[1], step[2], stone, 2.0)
	_box(pen, -76, 2, -16, 58, stone, 1.0, false)
	for step: Array in [[24, 46, 34], [42, 62, 46], [58, 78, 28]]:
		_box(pen, step[0], 0, step[1], step[2], stone, 2.0)
	_box(pen, 26, 2, 76, 26, stone, 1.0, false)
	_box(pen, 66, 2, 78, 26, dark, 1.0, false)
	_box(pen, -23, 2, -15, 56, dark, 1.0, false)
	_stones(pen, [[-72, 58], [-54, 84], [-36, 70], [-72, 22], [-40, 12], [32, 18], [48, 32], [54, 10]], dark)
	_layer(pen, 0)
	_arch(pen, -48, 34, 13, 32, _color("light"))
	_arch(pen, -48, 38, 9, 25, VOID)
	_plank(pen, Vector2(-58, 44), Vector2(-39, 55), 1.8, _color("wood"))
	# What is left of the roof, holding on.
	_layer(pen, 1)
	var roof := _color("roof")
	_plank(pen, Vector2(-86, 68), Vector2(-46, 105), 5.5, roof)
	_plank(pen, Vector2(-52, 99), Vector2(-40, 100), 3.6, roof)
	for i in 3:
		_mark(pen, Vector2(-79 + i * 10, 81 + i * 9), Vector2(-73 + i * 10, 74 + i * 9), 0.9, _shade(roof))
	_layer(pen, 2)
	_rubble(pen, [[-6, 4, 9], [10, 2, 7], [22, 5, 10], [2, 10, 6], [70, 3, 8]], stone)
	_layer(pen, 3)
	_ivy(pen, [[-76, 12, 9], [-70, 24, 8], [-78, 36, 7], [-64, 8, 8], [48, 44, 7], [56, 38, 8], [62, 28, 6]])


func _ruin_tower(pen: PuppetPen) -> void:
	pen.contact(Vector2(0, -8), Vector2(56, 17))
	var stone := _color("stone")
	var dark := _shade(stone)
	_layer(pen, -2)  # the inside of the far wall
	_box(pen, -30, 60, 26, 98, _shade(dark))
	_layer(pen, -1)
	_disc(pen, 0, 7, 42, 13, stone)
	for step: Array in [[-40, -22, 134], [-25, -8, 116], [-11, 8, 96], [5, 24, 78], [21, 40, 88]]:
		_box(pen, step[0], 6, step[1], step[2], stone, 2.0)
	_box(pen, -39, 4, 39, 74, stone, 1.0, false)
	_box(pen, 20, 4, 40, 76, dark, 1.0, false)
	_stones(pen, [[-35, 116], [-20, 98], [-34, 84], [-6, 82], [4, 64], [-34, 30], [8, 24]], dark)
	_layer(pen, 0)
	_stroke(pen, Vector2(-40, 14), Vector2(0, 2), Vector2(40, 14), 4.0, 4.0, _color("light"))
	_slit(pen, -26, 58)
	# A hole that something big left.
	_layer(pen, 1)
	_disc(pen, 20, 57, 11, 13, _color("light"))
	_disc(pen, 20, 57, 8, 10, VOID)
	_layer(pen, 2)
	_arch(pen, -4, -1, 18, 49, _color("light"))
	_arch(pen, -4, 0, 14, 45, VOID)
	_plank(pen, Vector2(-18, 14), Vector2(9, 34), 2.6, _color("wood"))
	_layer(pen, 3)
	_rubble(pen, [[34, 3, 11], [22, 0, 7], [46, 0, 6], [-32, 1, 7]], stone)
	_layer(pen, 4)
	_ivy(pen, [[-40, 122, 7], [-36, 110, 8], [-41, 98, 7], [-36, 86, 6], [38, 84, 7], [36, 72, 6], [-42, 16, 8]])


## Like the gate, but half of the arch is on the ground.
func _ruin_arch(pen: PuppetPen) -> void:
	var stone := _color("stone")
	var dark := _shade(stone)
	for side: float in [-1, 1]:
		pen.contact(Vector2(side * 38, -3), Vector2(18, 7))
	_layer(pen, 0)
	_stroke(pen, Vector2(-38, 62), Vector2(-36, 98), Vector2(12, 95), 11.0, 8.5, stone)
	_box(pen, -49, 0, -27, 72, stone)
	_box(pen, 27, 0, 49, 58, stone)
	_box(pen, 27, 40, 38, 72, stone)
	_box(pen, 41, 2, 49, 56, dark, 1.0, false)
	_box(pen, -31, 2, -27.5, 68, dark, 1.0, false)
	for joint: Array in [[-46, 78, -33, 72], [-37, 94, -26, 82], [-19, 102, -15, 87], [0, 104, 0, 88]]:
		_mark(pen, Vector2(joint[0], joint[1]), Vector2(joint[2], joint[3]), 0.9, dark)
	_stones(pen, [[-45, 42], [-42, 20], [30, 48], [31, 22]], dark)
	_layer(pen, 1)
	_box(pen, -53, -1, -24, 9, _color("light"))
	_box(pen, 24, -1, 53, 9, _color("light"))
	_layer(pen, 2)
	_plank(pen, Vector2(48, 4), Vector2(64, 12), 7.0, stone)
	_rubble(pen, [[66, 0, 6], [-56, 1, 6]], stone)
	_layer(pen, 3)
	_ivy(pen, [[-50, 66, 8], [-46, 78, 7], [-49, 54, 6], [-24, 98, 6], [44, 58, 7], [50, 48, 6], [-54, 10, 6]])


# --- The doors of the dungeons ----------------------------------------------

## 1. The ship without a crew, run aground. You go in through its side.
func _ship(pen: PuppetPen) -> void:
	pen.contact(Vector2(0, -8), Vector2(92, 20))
	var wood := _color("wood")
	var dark := _shade(wood)
	var pale := _color("wood_light")
	var sail := _color("sail")
	_layer(pen, -6)
	_mark(pen, Vector2(-7, 186), Vector2(-70, 84), 0.8, PuppetPen.INK)
	_mark(pen, Vector2(-7, 186), Vector2(74, 104), 0.8, PuppetPen.INK)
	_stroke(pen, Vector2(6, 40), Vector2(2, 120), Vector2(-8, 200), 5.0, 3.0, wood, true, true)
	_stroke(pen, Vector2(-60, 82), Vector2(-74, 92), Vector2(-90, 104), 4.0, 2.0, wood)
	_layer(pen, -5)
	var blow := _wave(1.6) * 2.0
	for i in 5:
		var x := -36.0 + i * 16.0
		_stroke(pen, Vector2(x, 124), Vector2(x + blow, 110), Vector2(x + blow * 2.0, 90 + (i * 7) % 12), 8.5, 1.0, sail)
	pen.slab(Vector3(-44, 116, 0), Vector3(-48, 168, 0), Vector3(32, 176, 0), 3.0, sail)
	pen.slab(Vector3(22, 122, 0), Vector3(18, 172, 0), Vector3(31, 173, 0), 3.0, _shade(sail), false)
	for way: float in [-1, 1]:
		_mark(pen, Vector2(-8 - 15 * way, 132), Vector2(-8 + 15 * way, 160), 3.2, _color("mark"))
	_layer(pen, -4)
	_stroke(pen, Vector2(-54, 168), Vector2(-8, 173), Vector2(38, 178), 2.6, 2.6, wood)
	_box(pen, -19, 184, 5, 195, dark)
	# The castle at the stern: the lamps are still lit.
	_layer(pen, -2)
	pen.slab(Vector3(34, 60, 0), Vector3(40, 112, 0), Vector3(84, 118, 0), 3.0, wood)
	_plank(pen, Vector2(35, 112), Vector2(88, 119), 3.4, pale)
	for x: float in [52, 70]:
		_arch(pen, x, 88, 5, 15, _color("glow"))
	_layer(pen, 0)
	_stroke(pen, Vector2(-52, 62), Vector2(-6, 2), Vector2(54, 64), 24.0, 28.0, wood)
	_stroke(pen, Vector2(-46, 50), Vector2(-3, -10), Vector2(60, 52), 10.0, 14.0, dark, false)
	for y: float in [-13, -3, 8]:
		_stroke(pen, Vector2(-60 - y * 0.4, 62 + y), Vector2(-6, 2 + y), Vector2(66 + y * 0.4, 62 + y), 0.8, 0.8, _shade(dark), false)
	_layer(pen, 1)
	_stroke(pen, Vector2(-68, 82), Vector2(-6, 34), Vector2(76, 88), 3.6, 3.6, pale)
	for way: float in [-1, 1]:
		_mark(pen, Vector2(-51 - 7 * way, 44), Vector2(-51 + 7 * way, 60), 2.0, _color("mark"))
	# The hole, with broken boards all round.
	_layer(pen, 2)
	_inside(pen, 23, 54)
	_layer(pen, 3)
	for splinter: Array in [[-27, 8, -14, 14], [-28, 24, -13, 26], [-24, 42, -11, 38], [-9, 58, -5, 43], [10, 58, 7, 46], [25, 42, 12, 37], [28, 24, 15, 28], [27, 9, 16, 12]]:
		var from := Vector2(splinter[0], splinter[1])
		var to := Vector2(splinter[2], splinter[3])
		_stroke(pen, from, (from + to) / 2, to, 3.8, 0.5, pale)
	_layer(pen, 4)
	for heap: Array in [[-58, 5, 35, 12], [57, 5, 34, 13], [-74, 0, 18, 7], [76, 0, 16, 7]]:
		_disc(pen, heap[0], heap[1], heap[2], heap[3], _color("sand"))
	for x: float in [-64, 48]:
		_stroke(pen, Vector2(x - 9, 9), Vector2(x, 13), Vector2(x + 9, 9), 1.0, 1.0, _shade(_color("sand")), false)


## 2. The mine that breathes: a throat of rock held open with beams.
func _mine(pen: PuppetPen) -> void:
	pen.contact(Vector2(0, -8), Vector2(94, 20))
	var rock := _color("rock")
	var light := _color("light")
	for heap: Array in [[-5, 6, 92, 42, 34], [-4, -44, 62, 34, 34], [-4, 46, 60, 34, 34], [-3, -58, 28, 27, 29], [-3, 60, 27, 25, 28], [-2.5, 0, 74, 40, 26]]:
		_layer(pen, heap[0])
		_disc(pen, heap[1], heap[2], heap[3], heap[4], rock, true, true)
		pen.ellipse(Vector2(heap[1] - heap[3] * 0.25, -heap[2] - heap[4] * 0.5), Vector2(heap[3] * 0.45, heap[4] * 0.22), light, -0.2)
	_layer(pen, -2)
	_box(pen, -30, 0, 30, 66, rock, 6.0, false)
	# Silver scars and blue veins, as the ones inside.
	_layer(pen, -1.5)
	for vein: Array in [[-60, 58, -54, 48, -57, 36], [18, 112, 24, 104, 20, 94], [66, 44, 60, 36, 64, 26]]:
		_stroke(pen, Vector2(vein[0], vein[1]), Vector2(vein[2], vein[3]), Vector2(vein[4], vein[5]), 0.5, 1.5, _color("vein"), false)
	_layer(pen, 0)
	_inside(pen, 25, 58)
	# The rails come out of the dark towards us.
	_layer(pen, 0.5)
	for i in 4:
		var y := 17.0 - i * 6.0
		var half := 8.0 + i * 2.2
		_mark(pen, Vector2(-half, y), Vector2(half, y), 1.6, _color("wood"))
	for side: float in [-1, 1]:
		_mark(pen, Vector2(side * 5, 20), Vector2(side * 12, -4), 1.2, light)
	_layer(pen, 1)
	var wood := _color("wood")
	_plank(pen, Vector2(-31, -2), Vector2(-26, 62), 5.5, wood)
	_plank(pen, Vector2(31, -2), Vector2(26, 62), 5.5, wood)
	_plank(pen, Vector2(-24, 46), Vector2(-12, 60), 3.0, _shade(wood))
	_plank(pen, Vector2(24, 46), Vector2(12, 60), 3.0, _shade(wood))
	_layer(pen, 2)
	_plank(pen, Vector2(-42, 63), Vector2(42, 67), 6.5, wood)
	for x: float in [-28, 28]:
		_disc(pen, x, 65 + x * 0.05, 1.8, 1.8, _color("iron"), false)
	_layer(pen, 3)
	for side: float in [-1, 1]:
		var swing := _wave(1.8, side) * 2.0
		var at := Vector2(side * 40 + swing, 43)
		_mark(pen, Vector2(side * 40, 60), at + Vector2(0, 8), 1.0, PuppetPen.INK)
		_box(pen, at.x - 5, at.y - 7, at.x + 5, at.y + 7, _color("glow"))
		_plank(pen, at + Vector2(-6, 7), at + Vector2(6, 7), 1.8, _color("iron"))
		_plank(pen, at + Vector2(-6, -7), at + Vector2(6, -7), 1.8, _color("iron"))
		pen.glow(Vector2(at.x, -at.y), Vector2(20, 20), Color(_color("glow"), 0.4))
	_layer(pen, 4)
	for crystal: Array in [[-66, -72, 24, 5], [-60, -56, 32, 5.5], [-53, -46, 17, 4], [58, 54, 20, 4.5], [65, 70, 30, 5.5]]:
		_stroke(pen, Vector2(crystal[0], 3), Vector2(crystal[0], 12), Vector2(crystal[1], crystal[2]), crystal[3], 0.8, _color("crystal"), true, true)
	_rubble(pen, [[-74, 2, 8], [-44, 0, 7], [50, 0, 7], [76, 2, 8]], rock)
	# Its breath: out, slowly, and in again.
	var out := fposmod(_time * 0.3, 1.0)
	for i in 2:
		var far := fposmod(out + i * 0.5, 1.0)
		pen.glow(Vector2(sin(i * 3.0) * 10, -26 + far * 26), Vector2(16, 9) * (0.6 + far * 1.4), Color(1, 1, 1, 0.35 * sin(PI * far)))


## 3. The drowned library: its roof is an open book, and its ink runs over.
func _scriptorium(pen: PuppetPen) -> void:
	pen.contact(Vector2(0, -8), Vector2(84, 18))
	var stone := _color("stone")
	var dark := _shade(stone)
	var cover := _color("roof")
	var page := _color("page")
	var ink := _color("ink")
	# The quill of a giant, left stuck in the roof.
	_layer(pen, -5)
	_stroke(pen, Vector2(56, 116), Vector2(54, 144), Vector2(84, 171), 10.0, 1.5, page)
	for barb: Array in [[60, 118, 76, 120], [62, 129, 82, 134], [66, 141, 86, 149]]:
		_stroke(pen, Vector2(barb[0], barb[1]), Vector2(barb[0] + 8, barb[1] + 1), Vector2(barb[2], barb[3]), 7.0, 1.2, page)
	_stroke(pen, Vector2(44, 84), Vector2(56, 138), Vector2(80, 166), 1.8, 0.8, _color("trim"), false)
	for i in 2:  # pages that never fall
		var y := 142.0 - i * 24.0 + 4.0 * _wave(1.2, i * 2.0)
		var x := -46.0 - i * 24.0
		_layer(pen, -4.5)
		_plank(pen, Vector2(x - 8, y - 3 + i * 5), Vector2(x + 8, y + 3 - i * 5), 5.5, page)
		_mark(pen, Vector2(x - 4, y - 1 + i * 2), Vector2(x + 4, y + 2 - i * 3), 0.8, ink)
	_layer(pen, -3)
	_triangle(pen, 0, 72, 64, 56, stone)
	_box(pen, -60, 0, 60, 76, stone)
	_box(pen, 46, 2, 60, 74, dark, 1.0, false)
	_stones(pen, [[-54, 62], [-30, 70], [22, 66], [-54, 12], [-34, 20], [28, 14]], dark)
	for side: float in [-1, 1]:  # the pages, and the cover over them
		_layer(pen, -2)
		_plank(pen, Vector2(side * 76, 66), Vector2(0, 126), 6.0, page)
		for shift: float in [-2.2, 1.4]:
			_mark(pen, Vector2(side * 76, 66 + shift), Vector2(0, 126 + shift), 0.6, _shade(page))
		_layer(pen, -1)
		_plank(pen, Vector2(side * 84, 72), Vector2(side * -2, 139), 4.6, cover if side < 0 else _shade(cover))
	_layer(pen, 0)
	_disc(pen, 0, 134, 9, 11, _color("trim"), true, true)
	_stroke(pen, Vector2(34, 104), Vector2(38, 90), Vector2(33 + _wave(1.5) * 2, 72), 3.0, 3.6, _color("ribbon"))
	# A round window like a porthole, and the sea on the other side.
	_layer(pen, 1)
	_disc(pen, 0, 97, 14, 14, _color("trim"))
	_disc(pen, 0, 97, 10.5, 10.5, _color("glow"))
	var swim := fposmod(_time * 0.25, 1.0) * 13.0 - 5.0
	pen.ellipse(Vector2(swim, -97), Vector2(4.0, 2.2), ink)
	pen.ellipse(Vector2(swim - 4.0, -97), Vector2(1.4, 2.6), ink)
	for x: float in [-44, 44]:
		_layer(pen, 1)
		_arch(pen, x, 34, 9, 27, _color("light"), true)
		_arch(pen, x, 36, 6, 21, ink, true, false)
		for i in 3:
			var drop := 10.0 + 6.0 * i + 4.0 * _wave(0.9, x + i * 2.0)
			_stroke(pen, Vector2(x - 5 + i * 5, 37), Vector2(x - 5 + i * 5, 30), Vector2(x - 5 + i * 5, 34 - drop), 1.8, 2.6, ink, false)
	_layer(pen, 2)
	_way_in(pen, 18, 52, _color("light"), true)
	_layer(pen, 3)
	_disc(pen, 0, 0, 50, 9, ink)
	_disc(pen, -30, 3, 22, 7, ink, false)
	_disc(pen, 34, 2, 24, 7, ink, false)
	pen.ellipse(Vector2(-18, -3), Vector2(13, 1.7), _color("gleam"))
	pen.ellipse(Vector2(22, 2), Vector2(8, 1.2), _color("gleam"))
	_layer(pen, 4)
	for side: float in [-1, 1]:
		var x := side * 66
		_stroke(pen, Vector2(x, 0), Vector2(x - 2, 16), Vector2(x + 5, 34), 4.0, 2.8, _color("coral"))
		_stroke(pen, Vector2(x, 12), Vector2(x - 12, 14), Vector2(x - 11, 26), 3.0, 2.4, _color("coral"))
		_stroke(pen, Vector2(x + 1, 8), Vector2(x + 12, 8), Vector2(x + 13, 20), 3.0, 2.4, _color("coral"))


## 4. The old whale: tired, not wicked. Its tongue is the way in.
func _whale(pen: PuppetPen) -> void:
	pen.contact(Vector2(0, -8), Vector2(98, 22))
	var skin := _color("skin")
	var sway := _wave(1.3) * 1.5
	_layer(pen, -4)  # the island it carries, with its trees
	_stroke(pen, Vector2(-14, 106), Vector2(-15, 116), Vector2(-14 + sway, 126), 3.2, 2.4, _color("bark"))
	_stroke(pen, Vector2(16, 104), Vector2(17, 110), Vector2(17 + sway, 116), 2.6, 2.0, _color("bark"))
	_layer(pen, -3.5)
	_disc(pen, -14 + sway, 137, 17, 14, _color("leaf"), true, true)
	_disc(pen, 18 + sway, 123, 11, 9.5, _color("leaf"), true, true)
	_layer(pen, -2)
	_stroke(pen, Vector2(-32, 98), Vector2(0, 112), Vector2(34, 97), 7.0, 6.0, _color("grass"))
	_layer(pen, -1)
	_stroke(pen, Vector2(-46, 38), Vector2(0, 90), Vector2(46, 38), 37.0, 37.0, skin, true, true)
	_disc(pen, 0, 62, 74, 40, skin)
	_box(pen, -46, 2, 46, 60, skin, 4.0, false)
	for spot: Array in [[-42, 82, 6], [-31, 91, 4], [44, 84, 5], [66, 66, 4], [8, 95, 3.5]]:
		_disc(pen, spot[0], spot[1], spot[2], spot[2] * 0.8, _color("light"), false)
	_layer(pen, 0)  # the mouth, as wide as a door for two carts
	_disc(pen, 0, 40, 53, 37, _color("lip"))
	_box(pen, -53, 4, 53, 40, _color("lip"), 6.0)
	_disc(pen, 0, 38, 47, 32, _color("mouth"), false)
	_box(pen, -47, 6, 47, 38, _color("mouth"), 4.0, false)
	var beat := pow(maxf(0.0, _wave(3.0)), 4.0)  # its heart, at the back
	_disc(pen, 0, 34, 33 + beat * 3, 24 + beat * 3, VOID.lerp(_color("glow"), 0.45), false)
	_disc(pen, 0, 30, 21 + beat * 3, 17 + beat * 3, VOID, false)
	_disc(pen, 0, 28, 10 + beat * 3, 9 + beat * 3, _color("glow"), false)
	pen.glow(Vector2(0, -30), Vector2(56, 44), Color(_color("glow"), 0.22 + 0.2 * beat))
	_layer(pen, 1)
	for i in 9:
		var side := (i - 4) / 4.0
		var root := Vector2(side * 45, 71 - 27 * side * side)
		_stroke(pen, root, root + Vector2(-side, -5), root + Vector2(-side * 2, -10 + 3 * absf(side)), 4.6, 3.6, _color("tooth"))
	_layer(pen, 2)
	_stroke(pen, Vector2(-60, 14), Vector2(0, 0), Vector2(60, 14), 10.0, 10.0, _color("belly"))
	_layer(pen, 3)
	_stroke(pen, Vector2(0, 19), Vector2(0, 12), Vector2(0, 6), 17.0, 20.0, _color("tongue"), true, true)
	_mark(pen, Vector2(0, 26), Vector2(0, -8), 1.2, _shade(_color("tongue")))
	_layer(pen, 4)
	var closed := fmod(_time, 5.0) < 0.2
	for side: float in [-1, 1]:
		var x := side * 67
		_disc(pen, x, 52, 8.5, 8.5, skin if closed else Color.WHITE)
		if not closed:
			_disc(pen, x - side, 50, 4.6, 5.0, PuppetPen.INK, false)
			_disc(pen, x - side * 2.5, 52, 1.4, 1.4, Color.WHITE, false)
		_stroke(pen, Vector2(x - side * 9, 62), Vector2(x, 61), Vector2(x + side * 10, 53), 3.4, 3.0, _shade(skin))
	for shell: Array in [[-58, 74, 5], [-67, 68, 3.6], [57, 76, 4.2]]:
		_disc(pen, shell[0], shell[1], shell[2], shell[2], _color("tooth"))
		_disc(pen, shell[0], shell[1] + 0.5, shell[2] * 0.45, shell[2] * 0.4, VOID, false)
	_layer(pen, 5)
	_rubble(pen, [[-78, 2, 9], [80, 2, 8]], _color("rock"))


## 5. The dance of the dead: the door is the mouth of a skull.
func _ossuary(pen: PuppetPen) -> void:
	pen.contact(Vector2(0, -8), Vector2(90, 20))
	var stone := _color("stone")
	var dark := _shade(stone)
	var bone := _color("bone")
	_layer(pen, -4)
	_box(pen, -58, 0, 58, 70, stone)
	_stones(pen, [[-52, 54], [44, 50], [-54, 34], [43, 30]], dark)
	for side: float in [-1, 1]:
		var x := side * 66
		_layer(pen, -3)
		_box(pen, x - 13, 0, x + 13, 74, stone)
		_box(pen, x + 4, 2, x + 13, 72, dark, 1.0, false)
		_layer(pen, -2)
		_box(pen, x - 17, 72, x + 17, 81, _color("light"))
		_box(pen, x - 17, -1, x + 17, 8, _color("light"))
		_dancer(pen, x, 81, side)
	_layer(pen, 0)
	_disc(pen, 0, 88, 48, 42, bone, true, true)
	_box(pen, -31, 44, 31, 76, bone, 5.0)
	for side: float in [-1, 1]:  # the jaw holds the door on both sides
		_stroke(pen, Vector2(side * 33, 56), Vector2(side * 37, 30), Vector2(side * 31, 5), 6.5, 8.5, bone)
	_box(pen, -30, 46, 30, 74, bone, 4.0, false)
	pen.ellipse(Vector2(-19, -115), Vector2(14, 6), Color.WHITE, -0.45)
	_layer(pen, 1)
	_inside(pen, 23, 54)
	_layer(pen, 2)
	for i in 5:
		_box(pen, -22.5 + i * 9, 42 - (2 - absf(i - 2)) * 0.8, -14.5 + i * 9, 57, bone, 2.0)
	var stare := 1.0 + 0.12 * _wave(2.5)
	_layer(pen, 3)
	for side: float in [-1, 1]:
		_disc(pen, side * 20, 88, 13.5, 14, VOID)
		_disc(pen, side * 20, 86, 6.0 * stare, 6.5 * stare, _color("glow"), false)
		_disc(pen, side * 20, 86, 2.6, 2.8, Color.WHITE, false)
		pen.glow(Vector2(side * 20, -86), Vector2(19, 19), Color(_color("glow"), 0.35))
		_stroke(pen, Vector2(side * 2.6, 66), Vector2(side * 3, 69), Vector2(side * 1.4, 74), 2.6, 1.0, VOID, false)
	_mark(pen, Vector2(26, 124), Vector2(20, 114), 1.0, dark)
	_mark(pen, Vector2(20, 114), Vector2(26, 107), 1.0, dark)


## A little skeleton that has not lost the beat. [param way]: its partner's side.
func _dancer(pen: PuppetPen, x: float, y: float, way: float) -> void:
	var bone := _color("bone")
	var beat := _wave(4.0)
	var hop := absf(_wave(4.0)) * 3.0
	var hip := Vector2(x + beat * 2.0, y + 13 + hop)
	var neck := hip + Vector2(-beat * 2.0, 13)
	_layer(pen, -1)
	for side: float in [-1, 1]:
		var foot := Vector2(x + side * 6, y + 2 + (hop * 2.0 if side * beat > 0 else 0.0))
		_stroke(pen, hip, hip + Vector2(side * 9, -4), foot, 1.7, 1.7, bone)
		var hand := neck + Vector2(side * 15, 6.0 + 9.0 * beat * side * way)
		_stroke(pen, neck + Vector2(0, -2), neck + Vector2(side * 9, -5), hand, 1.6, 1.6, bone)
	_stroke(pen, hip, (hip + neck) / 2, neck, 2.0, 1.8, bone)
	_mark(pen, neck + Vector2(-4, -5), neck + Vector2(4, -5), 1.7, bone)
	_disc(pen, neck.x, neck.y + 8, 7.5, 7.0, bone)
	for side: float in [-1, 1]:
		_disc(pen, neck.x + side * 2.9, neck.y + 8, 1.9, 2.2, VOID, false)
	_mark(pen, neck + Vector2(-2, 3.4), neck + Vector2(2, 3.4), 0.6, VOID)


## 6. The clock of Mayda: the hands jump, the wheels turn.
func _clock(pen: PuppetPen) -> void:
	pen.contact(Vector2(0, -8), Vector2(88, 19))
	var wall := _color("wall")
	var brass := _color("brass")
	var dark := _shade(brass)
	_layer(pen, -6)
	_gear(pen, -60, 88, 21, 0.5, _color("copper"))
	_layer(pen, -5.5)
	_gear(pen, 62, 136, 18, -0.6, _color("copper"))
	_layer(pen, -5)
	_gear(pen, 64, 88, 23, 0.45, brass)
	# The face.
	_layer(pen, -2)
	_wheel(pen, 0, 112, 56, brass)
	_stroke(pen, Vector2(4, 61), Vector2(42, 70), Vector2(51, 108), 2.5, 2.5, dark, false)
	_wheel(pen, 0, 112, 47, _color("face"))
	for i in 12:
		var way := Vector2.from_angle(i * TAU / 12.0)
		var long := 10.0 if i % 3 == 0 else 5.0
		_mark(pen, Vector2(0, 112) + way * 42.0, Vector2(0, 112) + way * (42.0 - long), 2.0 if i % 3 == 0 else 1.2, PuppetPen.INK)
	_layer(pen, -1)
	# A jump each second, with its little rebound.
	var second := floorf(_time) + minf(1.0, spring(fmod(_time, 1.0) * 1.5))
	for hand: Array in [[2.3 - second * TAU / 720.0, 25.0, 3.2], [1.1 - second * TAU / 60.0, 37.0, 2.2]]:
		var tip := Vector2(0, 112) + Vector2.from_angle(hand[0]) * float(hand[1])
		_stroke(pen, Vector2(0, 112), (Vector2(0, 112) + tip) / 2, tip, hand[2], 0.9, _color("hand"))
	_disc(pen, 0, 112, 5, 5, brass)
	_layer(pen, 0)
	_box(pen, -68, 0, 68, 58, wall)
	_box(pen, 54, 2, 68, 56, _shade(wall), 1.0, false)
	for side: float in [-1, 1]:
		var x := side * 46
		_box(pen, side * 63 - 5, 4, side * 63 + 5, 56, brass)
		_disc(pen, x, 34, 9.5, 9.5, brass)
		_disc(pen, x, 34, 6.5, 6.5, _color("face"), false)
		_mark(pen, Vector2(x, 34), Vector2(x, 34) + Vector2.from_angle(1.6 + 0.8 * _wave(3.0, side)) * 5.0, 0.9, PuppetPen.INK)
	_layer(pen, 1)
	_plank(pen, Vector2(-74, 60), Vector2(74, 60), 5.0, brass)
	_plank(pen, Vector2(-73, 57.5), Vector2(73, 57.5), 2.0, dark, false)
	_plank(pen, Vector2(-74, 4), Vector2(74, 4), 5.0, brass)
	_layer(pen, 2)
	_way_in(pen, 20, 52, brass)
	var weight := Vector2(9.0 * _wave(PI), 24)
	_mark(pen, Vector2(0, 50), weight, 0.9, brass)
	_disc(pen, weight.x, weight.y, 5, 5, brass)
	# Steam, from a pipe that has seen better centuries.
	_layer(pen, -3)
	_box(pen, -40, 150, -30, 172, _color("copper"))
	_box(pen, -43, 168, -27, 174, brass)
	for i in 2:
		var far := fposmod(_time * 0.45 + i * 0.5, 1.0)
		pen.glow(Vector2(-35 - far * 8, -178 - far * 20), Vector2(8, 7) * (0.7 + far), Color(1, 1, 1, 0.7 * (1.0 - far)))


## A wheel with eight teeth. [param speed]: turns, in radians per second.
func _gear(pen: PuppetPen, x: float, y: float, radius: float, speed: float, color: Color) -> void:
	for i in 4:
		var way := Vector2.from_angle(_time * speed + i * PI / 4.0) * (radius + 5.0)
		_plank(pen, Vector2(x, y) - way, Vector2(x, y) + way, 4.2, color)
	_disc(pen, x, y, radius, radius, color, true, true)
	_disc(pen, x, y, radius * 0.55, radius * 0.55, _shade(_shade(color)), false)
	_disc(pen, x, y, radius * 0.22, radius * 0.22, color, false)


## 7. The cathedral of a perfect city: everything lit and nobody inside.
func _cathedral(pen: PuppetPen) -> void:
	pen.contact(Vector2(0, -8), Vector2(92, 20))
	var stone := _color("stone")
	var dark := _shade(stone)
	var trim := _color("trim")
	_layer(pen, -4)
	_triangle(pen, 0, 104, 50, 60, _color("roof"))
	_layer(pen, -3.5)
	_plank(pen, Vector2(0, 158), Vector2(0, 184), 1.9, trim)
	_plank(pen, Vector2(-7, 175), Vector2(7, 175), 1.9, trim)
	_layer(pen, -3)
	_triangle(pen, 0, 98, 44, 54, stone)
	_box(pen, -46, 0, 46, 102, stone)
	for side: float in [-1, 1]:
		var x := side * 58
		_spire(pen, x, 132, 23, 66, 0)
		_layer(pen, 0)
		_box(pen, x - 19, 0, x + 19, 134, stone)
		_box(pen, x + 8, 2, x + 19, 130, dark, 1.0, false)
		_box(pen, x - 19, 84, x + 19, 89, _color("light"), 1.0, false)
		_layer(pen, 0.3)
		_arch(pen, x, 98, 6, 24, _color("glow"), true)
		_arch(pen, x, 48, 6, 24, _color("glow"), true)
		_box(pen, x - 22, -1, x + 22, 8, _color("light"))
	# The rose window, and the seven of the seven bishops.
	var panes: Array = _card["panes"]
	_layer(pen, -2)
	_disc(pen, 0, 112, 19, 19, trim)
	_disc(pen, 0, 112, 16, 16, PuppetPen.INK, false)
	for i in 7:
		var way := Vector2.from_angle(i * TAU / 7.0 + PI / 2) * 10.0
		_disc(pen, way.x, 112 + way.y, 4.3, 4.3, Color(String(panes[i])), false)
	_disc(pen, 0, 112, 4.2, 4.2, _color("glow"), false)
	for i in 7:
		_arch(pen, (i - 3) * 10.6, 70, 3.6, 17, Color(String(panes[i])), true)
	_layer(pen, 1)
	_way_in(pen, 18, 54, _color("light"), true)
	_layer(pen, 2)
	_box(pen, -34, -4, 34, 3, _color("light"))
	for candle: Array in [[-32, 17], [-39, 11], [32, 17], [39, 11]]:
		_box(pen, candle[0] - 2.8, 0, candle[0] + 2.8, candle[1], Color.WHITE, 1.0)
		_flame(pen, candle[0], candle[1], 11, _color("flame"))


## 8. The heart of the Veil: half of the arch is from here and the other half is
## not. Somebody has begun to sew it.
func _rift(pen: PuppetPen) -> void:
	pen.contact(Vector2(0, -6), Vector2(84, 18))
	var tear := _color("tear")
	var breath_in := _wave(2.0)
	_layer(pen, -3)
	_disc(pen, 0, 3, 46, 10, tear)
	_disc(pen, 0, 3, 35, 6.5, _color("deep"), false)
	# The tear, from its bright edge to the night inside.
	_layer(pen, -1)
	for skin: Array in [[tear, 0.0, true], [_color("edge"), 4.0, false], [_color("deep"), 7.0, false]]:
		var wide: float = 25.0 + breath_in * 1.8 - skin[1]
		var tall: float = 136.0 - skin[1] * 2.2
		_stroke(pen, Vector2(10, tall), Vector2(-22, 104), Vector2(4, 74), 0.5, wide, skin[0], skin[2])
		_stroke(pen, Vector2(4, 74), Vector2(18, 40), Vector2(-6, 6 + skin[1]), wide, 1.0, skin[0], skin[2])
	for star: Array in [[-6, 94, 1.6], [10, 78, 2.2], [-4, 62, 1.4], [12, 52, 1.8], [2, 34, 1.5], [0, 82, 1.2]]:
		var shine: float = star[2] * (1.0 + 0.35 * _wave(3.0, star[0]))
		_disc(pen, star[0], star[1], shine, shine, _color("star"), false)
	_layer(pen, 1)  # the stitches, in gold
	for stitch: Array in [[-21, 116, 14, 100], [-24, 98, 20, 112], [-26, 86, 35, 66], [-29, 68, 32, 84]]:
		_stroke(pen, Vector2(stitch[0], stitch[1]), Vector2((stitch[0] + stitch[2]) / 2.0, (stitch[1] + stitch[3]) / 2.0), Vector2(stitch[2], stitch[3]), 1.3, 1.3, _color("thread"))
	for side: float in [-1, 1]:
		var stone := _color("stone" if side < 0 else "other")
		var light := _color("light" if side < 0 else "other_light")
		_layer(pen, 2)
		_stroke(pen, Vector2(side * 63, 62), Vector2(side * 62, 140), Vector2(side * 9, 146), 14.0, 11.0, stone)
		_box(pen, side * 63 - 14, 0, side * 63 + 14, 76, stone)
		_box(pen, side * 63 + 5, 2, side * 63 + 14, 74, _shade(stone), 1.0, false)
		for joint: Array in [[76, 26, 51, 26], [76, 50, 51, 50], [76, 76, 51, 74], [71, 103, 50, 94], [56, 132, 43, 112], [29, 153, 25, 130]]:
			_mark(pen, Vector2(side * joint[0], joint[1]), Vector2(side * joint[2], joint[3]), 0.9, _shade(_shade(stone)))
		_layer(pen, 3)
		_box(pen, side * 63 - 18, -1, side * 63 + 18, 10, light)
	_layer(pen, 4)  # pieces of the other side that do not fall
	for piece: Array in [[36, 172, 7.0], [58, 160, 5.0], [80, 142, 6.0], [84, 116, 4.0]]:
		var y: float = piece[1] + 3.0 * _wave(1.4, piece[0])
		_plank(pen, Vector2(piece[0] - piece[2], y - 2), Vector2(piece[0] + piece[2], y + 3), piece[2] * 0.7, _color("other_light"))
	_ivy(pen, [[-76, 14, 7], [-80, 26, 6], [-74, 36, 5]])
	pen.glow(Vector2(2, -70), Vector2(62, 84) * (1.0 + 0.05 * breath_in), Color(_color("glow"), 0.3))
