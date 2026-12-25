class_name SceneryPuppet
extends Puppet
## What stands in the world and never moves from its place: trees, rocks and
## what is gathered. Its card (client/data/scenery_cartoon.json) says its shape
## and its colours; here is how each shape is drawn.
##
## A forest has hundreds of them, so each kind is drawn once in a few variants
## and all the trees share those drawings. The position gives the variant, the
## size and the tone of each one, so it looks the same every time we come back.
## Only the wind moves them, and that is up to the graphics card.

const CARDS := "res://data/scenery_cartoon.json"
const VARIANTS := 5
const SIZES := Vector2(0.86, 1.16)

static var _cards := {}
static var _drawings := {}  # "key:variant" -> Drawing

var _card := {}
var _random := RandomNumberGenerator.new()
var _drawing: Drawing


## One variant, ready for the graphics card.
class Drawing extends RefCounted:
	var mesh: ArrayMesh
	var plain: ShaderMaterial  # in a portrait or a review sheet
	var in_world: ShaderMaterial  # with parallax
	var shadow: ShaderMaterial


static func cards() -> Dictionary:
	if _cards.is_empty():
		var read: Dictionary = JSON.parse_string(FileAccess.get_file_as_string(CARDS))
		for key: String in read["scenery"]:
			_cards[key] = painted(read["scenery"][key])
	return _cards


## Reads the cards and makes the meshes, which are common to all the puppets.
static func prepare() -> void:
	cards()
	for count in range(PuppetPen.MESH_STEP, PuppetPen.MAX_PARTS + 1, PuppetPen.MESH_STEP):
		PuppetPen.mesh_for(count)


static func has_card(key: String) -> bool:
	return cards().has(key)


## [param place]: where it stands, in pixels of the world.
func setup(key: String, place := Vector2.ZERO) -> void:
	_card = cards()[key]
	_random.seed = hash(Vector2i(place.round()))
	var variant := _random.randi() % VARIANTS
	scale = Vector2.ONE * _random.randf_range(SIZES.x, SIZES.y)
	var warm := _random.randf_range(-0.05, 0.05)
	modulate = Color(1.0 + warm, 1.0 + _random.randf_range(-0.03, 0.03), 1.0 - warm)
	body_size = Vector2(_card["size"][0], _card["size"][1])
	var name_of_drawing := "%s:%d" % [key, variant]
	if not _drawings.has(name_of_drawing):
		_random.seed = hash(name_of_drawing)
		_drawings[name_of_drawing] = _draw_variant()
	_drawing = _drawings[name_of_drawing]
	material = _drawing.plain
	_mesh = _drawing.mesh
	RenderingServer.canvas_item_set_custom_rect(get_canvas_item(), true, reach())
	queue_redraw()


func _ready() -> void:
	set_process(false)  # Godot turns it on by itself just before


func _draw_variant() -> Drawing:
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
	made.set_shader_parameter("wind", float(_card.get("wind", 0.0)))
	_pen.show_on(made)
	return made


func cast_shadow_in(layer: Node, body: Node2D = self) -> void:
	material = _drawing.in_world
	shadow = PuppetShadow.new()
	shadow.material = _drawing.shadow
	shadow.owner_node = body
	shadow.scale = scale
	shadow.show_mesh(_mesh, reach())
	layer.add_child(shadow)


func build(pen: PuppetPen) -> void:
	call("_" + String(_card["shape"]), pen)


# --- Helpers ----------------------------------------------------------------

func _color(field: String) -> Color:
	return _card[field]


## A number around zero: what makes two trees different.
func _off(most: float) -> float:
	return _random.randf_range(-most, most)


func _at(x: float, y: float, z := 0.0) -> Vector3:
	return Vector3(x, y, z)


## A round mass of leaves.
func _clump(pen: PuppetPen, x: float, y: float, radius: float, color: Color, shaded := true) -> void:
	pen.ball(_at(x + _off(2.0), y + _off(2.0)), Vector3(radius, radius * 0.92, radius * 0.4) * (1.0 + _off(0.06)), color, shaded)


## A spot of light on the leaves, with a smaller one next to it.
func _gleam(pen: PuppetPen, x: float, y: float, radius: float, color: Color) -> void:
	pen.ellipse(Vector2(x, -y), Vector2(radius, radius * 0.55), color, -0.5)
	pen.ellipse(Vector2(x + radius * 1.15, -y - radius * 0.72), Vector2(radius, radius * 0.8) * 0.3, color, -0.3)


## A thin line drawn over what there is.
func _mark(pen: PuppetPen, from: Vector2, bend: Vector2, to: Vector2, width: float, color: Color) -> void:
	pen.flat_limb(Vector2(from.x, -from.y), Vector2(bend.x, -bend.y), Vector2(to.x, -to.y), width, width * 0.6, color, false, false)


# --- Trees ------------------------------------------------------------------

func _round_tree(pen: PuppetPen) -> void:
	pen.contact(Vector2(0, 1), Vector2(21, 8))
	pen.group(Vector3.ZERO, -4.0)
	var bark := _color("bark")
	pen.limb(_at(-2, 5), _at(-9, 3), _at(-13, 0, 2), 4.0, 2.0, bark, false)
	pen.limb(_at(2, 5), _at(8, 2), _at(12, 0, 3), 4.0, 2.0, bark, false)
	pen.limb(_at(0, 2), _at(_off(3), 22), _at(0, 46), 8.0, 6.5, bark)
	_mark(pen, Vector2(-3, 10), Vector2(-4, 16), Vector2(-3, 22), 0.8, bark.darkened(0.3))
	pen.group(Vector3.ZERO, 4.0)
	var leaf := _color("leaf")
	var dark := _color("dark")
	_clump(pen, 0, 50, 17, dark)
	_clump(pen, -22, 58, 17, dark)
	_clump(pen, 22, 57, 17, dark)
	_clump(pen, -16, 74, 19, leaf, false)
	_clump(pen, 17, 73, 18, leaf)
	_clump(pen, 1, 68, 20, leaf, false)
	_clump(pen, 1, 89, 18, leaf)
	_gleam(pen, -17 + _off(2), 81, 8.0, _color("light"))
	_gleam(pen, -2 + _off(3), 97, 6.0, _color("light"))
	for place: Vector2 in [Vector2(-8, 62), Vector2(12, 66), Vector2(5, 82)]:
		var x := place.x + _off(4)
		_mark(pen, Vector2(x - 4, place.y), Vector2(x, place.y - 4), Vector2(x + 4, place.y), 1.0, dark)


func _pine(pen: PuppetPen) -> void:
	pen.contact(Vector2(0, 1), Vector2(18, 7))
	pen.group(Vector3.ZERO, -4.0)
	pen.limb(_at(0, 1), _at(0, 10), _at(0, 24), 6.0, 5.0, _color("bark"))
	var leaning := _off(3.0)
	for i in 4:
		var y: float = [20.0, 42.0, 63.0, 82.0][i]
		var wide: float = [25.0, 21.0, 16.0, 11.0][i] * (1.0 + _off(0.07))
		var x := leaning * i / 3.0
		var color := _color("dark").lerp(_color("leaf"), i / 3.0)
		pen.group(Vector3.ZERO, i)
		# A skirt: a cone whose hem is a row of round tufts.
		pen.limb(_at(x, y + 8), _at(x, y + 20), _at(x, y + 34), wide * 0.72, 2.0, color)
		for n in 5:
			var side := (n - 2) / 2.0
			var tuft := wide * 0.3
			pen.ball(_at(x + side * (wide - tuft), y + 2 + 3.5 * absf(side)), Vector3(tuft, tuft * 1.05, 2), color, n > 2)
		pen.ball(_at(x, y + 9), Vector3(wide * 0.66, 7, 2), color, false, false)
		_mark(pen, Vector2(x - wide * 0.5, y + 9), Vector2(x - wide * 0.38, y + 15), Vector2(x - wide * 0.2, y + 20), 1.7, _color("light"))


func _dead_tree(pen: PuppetPen) -> void:
	pen.contact(Vector2(0, 1), Vector2(17, 7))
	pen.group(Vector3.ZERO)
	var bark := _color("bark")
	var way := 1.0 if _random.randf() < 0.5 else -1.0
	pen.limb(_at(-2, 5), _at(-8, 3), _at(-12, 0, 2), 4.0, 1.8, bark, false)
	pen.limb(_at(2, 5), _at(8, 2), _at(11, 0, 3), 4.0, 1.8, bark, false)
	pen.limb(_at(6 * way, 44), _at(16 * way, 50), _at((26 + _off(3)) * way, 72 + _off(5)), 3.2, 1.0, bark, false)
	pen.limb(_at(-1 * way, 34), _at(-16 * way, 38), _at((-25 + _off(3)) * way, 60 + _off(5)), 3.6, 1.1, bark, false)
	pen.limb(_at(-15 * way, 42), _at(-22 * way, 44), _at(-30 * way, 44 + _off(4)), 2.0, 0.8, bark, false)
	pen.limb(_at(5 * way, 50), _at(1 * way, 66), _at((-6 + _off(3)) * way, 84), 3.0, 1.0, bark, false)
	pen.limb(_at(18 * way, 55), _at(26 * way, 54), _at(32 * way, 58), 1.8, 0.8, bark, false)
	pen.limb(_at(0, 2), _at(-6 * way, 28), _at(6 * way, 53), 8.0, 3.4, bark)
	pen.ellipse(Vector2(-2 * way, -25), Vector2(2.9, 4.2), _color("dark"))
	_mark(pen, Vector2(-4, 8), Vector2(-5, 12), Vector2(-4, 16), 0.8, _color("dark"))
	_mark(pen, Vector2(3, 34), Vector2(3, 38), Vector2(4, 41), 0.7, _color("dark"))


func _birch(pen: PuppetPen) -> void:
	pen.contact(Vector2(0, 1), Vector2(15, 6))
	pen.group(Vector3.ZERO, -4.0)
	var bend := _off(4.0)
	pen.limb(_at(0, 1), _at(bend, 28), _at(0, 62), 5.2, 3.6, _color("bark"))
	for i in 4:
		var y := 8.0 + i * 9.0 + _off(1.5)
		var side := -1.0 if i % 2 == 0 else 1.0
		_mark(pen, Vector2(side * 4.2 + bend * 0.3, y), Vector2(side * 2 + bend * 0.3, y - 0.8), Vector2(bend * 0.3, y), 0.95, _color("marks"))
	pen.group(Vector3.ZERO, 4.0)
	var leaf := _color("leaf")
	_clump(pen, -10, 58, 13, _color("dark"))
	_clump(pen, 11, 61, 14, _color("dark"))
	_clump(pen, -11, 75, 14, leaf, false)
	_clump(pen, 10, 79, 14, leaf)
	_clump(pen, 0, 70, 14, leaf, false)
	_clump(pen, 0, 95, 13.5, leaf)
	_clump(pen, 0, 84, 13, leaf, false)
	_gleam(pen, -11 + _off(2), 81, 5.5, _color("light"))
	_gleam(pen, -3 + _off(2), 100, 5.0, _color("light"))
	for place: Vector2 in [Vector2(-4, 66), Vector2(8, 74)]:
		_mark(pen, place + Vector2(-3, 0), place + Vector2(0, -3), place + Vector2(3, 0), 0.9, _color("dark"))


func _bush(pen: PuppetPen) -> void:
	pen.contact(Vector2(0, 0), Vector2(27, 8))
	pen.group(Vector3.ZERO)
	var leaf := _color("leaf")
	_clump(pen, -13, 9, 10, _color("dark"))
	_clump(pen, 14, 9, 10, _color("dark"))
	_clump(pen, 0, 9, 11, _color("dark"))
	_clump(pen, -8, 17, 11, leaf, false)
	_clump(pen, 8, 16, 11, leaf)
	_clump(pen, 0, 21, 11, leaf)
	_gleam(pen, -8 + _off(2), 23, 5.0, _color("light"))
	if _random.randf() < 0.5:
		for place: Vector2 in [Vector2(-13, 11), Vector2(3, 13), Vector2(14, 14), Vector2(-3, 6)]:
			var at := Vector2(place.x + _off(2), -place.y)
			pen.ellipse(at, Vector2(3.0, 3.0), PuppetPen.INK)
			pen.ellipse(at, Vector2(2.1, 2.1), _color("berry"))
			pen.ellipse(at + Vector2(-0.6, -0.7), Vector2(0.6, 0.5), Color.WHITE)
	else:
		_mark(pen, Vector2(-2, 12), Vector2(2, 8), Vector2(6, 12), 1.0, _color("dark"))
		_mark(pen, Vector2(6, 21), Vector2(9, 18), Vector2(12, 21), 0.9, _color("dark"))


# --- Rocks ------------------------------------------------------------------

## A stone with a flat bright top. [param at]: the middle of its foot.
func _stone(pen: PuppetPen, x: float, y: float, wide: float, tall: float) -> void:
	var lean := _off(0.12) * wide
	pen.limb(_at(x - wide * 0.35, y + tall * 0.34), _at(x, y + tall * 0.4), _at(x + wide * 0.4, y + tall * 0.3), tall * 0.36, tall * 0.32, _color("color"), false)
	pen.ball(_at(x + lean, y + tall * 0.5), Vector3(wide * 0.72, tall * 0.5, 1), _color("color"))
	pen.ellipse(Vector2(x + lean - wide * 0.14, -y - tall * 0.72), Vector2(wide * 0.42, tall * 0.18), _color("light"), -0.12)


func _small_rock(pen: PuppetPen) -> void:
	pen.contact(Vector2(0, 0), Vector2(17, 5))
	pen.group(Vector3.ZERO)
	_stone(pen, 0, 0, 13, 15)
	var side := 11.0 if _random.randf() < 0.5 else -11.0
	pen.group(_at(0, 0, 3))
	_stone(pen, side, -2, 6, 8)


func _large_rock(pen: PuppetPen) -> void:
	pen.contact(Vector2(0, 0), Vector2(36, 10))
	var way := 1.0 if _random.randf() < 0.5 else -1.0
	pen.group(_at(0, 0, -2))
	_stone(pen, -6 * way, 0, 25, 42 + _off(4))
	pen.group(_at(0, 0, 1))
	_stone(pen, 16 * way, -1, 17, 25 + _off(3))
	_mark(pen, Vector2(-10 * way, 26), Vector2(-5 * way, 21), Vector2(-9 * way, 14), 1.0, _color("dark"))
	_mark(pen, Vector2(-7 * way, 21), Vector2(-3 * way, 19), Vector2(-1 * way, 20), 0.8, _color("dark"))
	pen.group(_at(0, 0, 3))
	if _random.randf() < 0.5:
		for x: float in [-26, -19, -12]:
			pen.ball(_at(x * way, 2 + _off(1)), Vector3(5.5, 4.5, 1), _color("moss"), x * way > -13)
	else:
		_stone(pen, -21 * way, -2, 9, 11)


func _ore(pen: PuppetPen) -> void:
	pen.contact(Vector2(0, 0), Vector2(30, 9))
	pen.group(_at(0, 0, -2))
	_stone(pen, -4, 0, 21, 33)
	pen.group(_at(0, 0, 2))
	_stone(pen, 14, -1, 14, 20)
	for place: Vector2 in [Vector2(-12, 22), Vector2(0, 26), Vector2(-6, 11), Vector2(-17, 9), Vector2(13, 13), Vector2(20, 6)]:
		_nugget(pen, place + Vector2(_off(1.5), _off(1.5)), _random.randf_range(3.0, 4.3))


## A bit of metal in the rock.
func _nugget(pen: PuppetPen, at: Vector2, radius: float) -> void:
	var turn := _off(0.6)
	var place := Vector2(at.x, -at.y)
	pen.ellipse(place, Vector2(radius + 1.2, radius * 0.8 + 1.2), PuppetPen.INK, turn)
	pen.ellipse(place, Vector2(radius, radius * 0.8), _color("ore"), turn, true)
	pen.ellipse(place + Vector2(-radius * 0.3, -radius * 0.3), Vector2(radius * 0.35, radius * 0.2), Color.WHITE.lerp(_color("ore"), 0.25), -0.5)


func _stone_blocks(pen: PuppetPen) -> void:
	pen.contact(Vector2(0, 0), Vector2(30, 9))
	for block: Array in [[-1.0, 17.0, 11.0, -1.0], [-13.0, 2.0, 13.0, 1.0], [13.0, 1.0, 12.0, 2.0]]:
		var x: float = block[0] + _off(1.5)
		var y: float = block[1]
		var wide: float = block[2]
		pen.group(_at(0, 0, block[3]))
		var turn := _off(1.5)
		# A front, and on it the top, lit.
		pen.slab(_at(x - wide, y), _at(x - wide, y + 15), _at(x + wide, y + 15 + turn), 2.5, _color("color"))
		pen.slab(_at(x - wide, y + 9), _at(x - wide, y + 15), _at(x + wide, y + 15 + turn), 2.5, _color("light"), false)
		_mark(pen, Vector2(x + 3, y + 7), Vector2(x + 5, y + 5), Vector2(x + 4, y + 2), 0.8, _color("dark"))


func _gems(pen: PuppetPen) -> void:
	pen.contact(Vector2(0, 0), Vector2(26, 8))
	for spike: Array in [[-6.0, -19.0, 25.0, 5.0], [7.0, 18.0, 27.0, 5.0], [0.0, -4.0, 42.0, 7.0], [-3.0, -11.0, 17.0, 4.5], [6.0, 9.0, 16.0, 4.5]]:
		pen.group(_at(0, 0, 12.0 - spike[2] * 0.2))
		var foot := _at(spike[0], 3)
		var tip := _at(spike[1] + _off(2), spike[2] + _off(3))
		var middle := foot.lerp(tip, 0.62)
		pen.limb(foot, foot.lerp(middle, 0.5), middle, spike[3] * 0.8, spike[3], _color("color"))
		pen.limb(middle, middle.lerp(tip, 0.5), tip, spike[3], 0.3, _color("color"))
		var left := Vector3(-spike[3] * 0.4, 0, 0)
		pen.limb(foot + left, middle + left, tip.lerp(middle, 0.25), 0.7, 0.9, _color("light"), false, false)
	pen.group(_at(0, 0, 14))
	for x: float in [-13, 0, 13]:
		pen.ball(_at(x + _off(1), 2), Vector3(7, 4.5, 1), _color("rock"), x > 0)
	pen.glow(Vector2(0, -20), Vector2(30, 30), Color(_color("color"), 0.28))


# --- Plants -----------------------------------------------------------------

func _reeds(pen: PuppetPen) -> void:
	pen.contact(Vector2(0, 0), Vector2(17, 5), 0.3)
	pen.group(Vector3.ZERO)
	for i in 5:
		var x := (i - 2) * 4.6
		var tip := _at(x * 2.0 + _off(3), 31 + _off(6) - absf(x))
		pen.limb(_at(x * 0.7, 0), _at(x, 18), tip, 2.9, 0.6, _color("dark") if i % 2 == 1 else _color("leaf"), false)
	pen.group(_at(0, 0, 1))
	for i in 3:
		var x := (i - 1) * 9.0 + _off(2)
		var y: float = [34.0, 43.0, 31.0][i] + _off(3)
		pen.limb(_at(x * 0.4, 1), _at(x * 0.7, y * 0.5), _at(x, y - 6), 1.4, 1.1, _color("leaf"), false)
		pen.limb(_at(x, y - 7), _at(x, y - 3), _at(x, y + 1), 2.7, 2.7, _color("head"))
		pen.limb(_at(x, y + 3), _at(x, y + 5), _at(x, y + 7), 0.6, 0.4, _color("dark"), false)


func _cactus(pen: PuppetPen) -> void:
	pen.contact(Vector2(0, 0), Vector2(24, 7))
	for lump: Array in [[0.0, 13.0, 11.5, 13.5, 0.0], [-14.0, 7.5, 8.0, 8.5, 1.0], [13.0, 6.5, 7.0, 7.5, 2.0]]:
		var x: float = lump[0] + _off(1)
		var y: float = lump[1]
		var wide: float = lump[2]
		var tall: float = lump[3]
		pen.group(_at(0, 0, lump[4]))
		pen.ball(_at(x, y), Vector3(wide, tall, 1), _color("color"))
		for side: float in [-0.5, 0.0, 0.5]:
			_mark(pen, Vector2(x + side * wide, y + tall * 0.72), Vector2(x + side * wide * 1.7, y), Vector2(x + side * wide, y - tall * 0.7), 0.8, _color("dark"))
		pen.ellipse(Vector2(x - wide * 0.5, -y - tall * 0.45), Vector2(wide * 0.2, tall * 0.13), _color("light"), -0.7)
		for i in 5:
			var way := Vector2.from_angle(PI * (0.12 + i * 0.19))
			var skin := Vector2(x, y) + way * Vector2(wide, tall)
			_mark(pen, skin - way, skin, skin + way * 4.0, 0.7, PuppetPen.INK)
		if lump[4] == 0.0 or _random.randf() < 0.4:
			for i in 5:
				var petal := Vector2.from_angle(i * TAU / 5.0) * 2.6
				pen.ellipse(Vector2(x + petal.x, -y - tall - 1 + petal.y), Vector2(2.3, 2.3), _color("flower"), 0.0, false, true)
			pen.ellipse(Vector2(x, -y - tall - 1), Vector2(1.8, 1.8), Color("ffe27a"))


## A rosette of leaves. The ones at the back are darker.
func _leaves(pen: PuppetPen, count: int, long: float, wide: float) -> void:
	pen.group(_at(0, 0, -2))
	for i in count:
		var side := (i - (count - 1) / 2.0) / ((count - 1) / 2.0)
		var tip := _at(side * long, long * (0.95 - 0.7 * absf(side)) + _off(2))
		var middle := _at(side * long * 0.55, long * (0.68 - 0.18 * absf(side)))
		var color := _color("dark") if i % 2 == 1 else _color("leaf")
		pen.limb(_at(side * 2, 1), _at(side * long * 0.3, long * 0.4), middle, wide * 0.55, wide, color, false)
		pen.limb(middle, middle.lerp(tip, 0.5), tip, wide, 0.5, color, false)


func _herb(pen: PuppetPen) -> void:
	pen.contact(Vector2(0, 0), Vector2(16, 5), 0.34)
	_leaves(pen, 7, 16.0, 2.9)
	for i in 3:
		var side := (i - 1) * 1.0
		var top := _at(side * 10 + _off(1.5), (30.0 if i == 1 else 21.0) + _off(2))
		pen.group(_at(0, 0, 4.0 if i != 1 else 1.0))
		pen.limb(_at(side * 1.5, 1), _at(side * 4, top.y * 0.6), top, 1.3, 1.0, _color("dark"), false)
		_bloom(pen, String(_card["bloom"]), Vector2(top.x, -top.y))


## The flower of a herb, on the tip of a stem.
func _bloom(pen: PuppetPen, style: String, at: Vector2) -> void:
	var flower := _color("flower")
	var heart := _color("heart")
	match style:
		"daisy":
			for i in 7:
				pen.ellipse(at + Vector2.from_angle(i * TAU / 7.0) * 4.0, Vector2(2.6, 2.6), flower, 0.0, false, true)
			pen.ellipse(at, Vector2(3.0, 3.0), heart)
		"spike":
			for i in 5:
				var wide := 3.5 - i * 0.55
				pen.ellipse(at + Vector2(0, 5.0 - i * 3.4), Vector2(wide, 2.4), flower, 0.0, i < 3, true)
			for i in 3:
				pen.ellipse(at + Vector2(-0.9, 4.0 - i * 3.6), Vector2(0.9, 0.7), heart)
		"umbel":
			for i in 5:
				var side := (i - 2) / 2.0
				pen.ellipse(at + Vector2(side * 6.4, 1.8 * absf(side)), Vector2(2.9, 2.4), flower, 0.0, false, true)
			for i in 5:
				pen.ellipse(at + Vector2((i - 2) * 3.0, 0.8 * absf(i - 2.0) - 0.4), Vector2(0.8, 0.7), heart)
		"berries":
			for place: Vector2 in [Vector2(-3.2, 2.0), Vector2(3.2, 2.2), Vector2(0, -1.6)]:
				pen.ellipse(at + place, Vector2(3.2, 3.2), flower, 0.0, false, true)
				pen.ellipse(at + place + Vector2(-1, -1.1), Vector2(1.0, 0.8), heart)
		"bell":
			for place: Vector2 in [Vector2(0, -4), Vector2(-3.0, 0), Vector2(3.0, 0.6), Vector2(0, 4)]:
				pen.ellipse(at + place, Vector2(2.3, 2.3), flower, 0.0, false, true)
				pen.ellipse(at + place + Vector2(-0.5, -0.7), Vector2(0.8, 0.6), heart)
		_:  # cluster
			for place: Vector2 in [Vector2(-4, 1.5), Vector2(4, 1.2), Vector2(0, -2.6), Vector2(0, 3)]:
				for i in 4:
					pen.ellipse(at + place + Vector2.from_angle(i * PI / 2 + 0.4) * 1.5, Vector2(1.5, 1.5), flower, 0.0, false, true)
				pen.ellipse(at + place, Vector2(1.0, 1.0), heart)


## The root sticks out of the ground, and it is not in the mood.
func _mandrake(pen: PuppetPen) -> void:
	pen.contact(Vector2(0, 0), Vector2(20, 6))
	_leaves(pen, 9, 23.0, 4.0)
	pen.group(_at(0, 0, 2))
	pen.ball(_at(0, 6), Vector3(9, 8.5, 1), _color("root"))
	for side: float in [-1, 1]:
		pen.ellipse(Vector2(side * 3.3, -7.5), Vector2(1.2, 1.6), PuppetPen.INK)
		_mark(pen, Vector2(side * 5.2, 11.2), Vector2(side * 3.5, 10.6), Vector2(side * 1.6, 9.8), 0.8, PuppetPen.INK)
	_mark(pen, Vector2(-1.8, 3.0), Vector2(0, 4.4), Vector2(1.8, 3.0), 0.7, PuppetPen.INK)
	pen.group(_at(0, 0, 3))
	for x: float in [-6, 0, 6]:
		_bloom(pen, "daisy" if x == 0.0 else "bell", Vector2(x, -17.0 - (2.0 if x == 0.0 else 0.0)))


func _cotton(pen: PuppetPen) -> void:
	pen.contact(Vector2(0, 0), Vector2(17, 5), 0.34)
	_leaves(pen, 5, 14.0, 3.0)
	for puff: Array in [[0.0, 31.0, 0.0], [-11.0, 21.0, 1.0], [11.0, 22.0, 2.0], [1.0, 15.0, 3.0]]:
		var at := _at(puff[0] + _off(1.5), puff[1] + _off(1.5))
		pen.group(_at(0, 0, puff[2]))
		pen.limb(_at(puff[0] * 0.15, 1), _at(puff[0] * 0.5, puff[1] * 0.6), at, 1.3, 1.0, _color("dark"), false)
		for i in 4:
			var way := Vector2.from_angle(i * PI / 2 + 0.8) * 3.0
			pen.ball(at + _at(way.x, way.y), Vector3(3.9, 3.7, 1), _color("flower"), way.x > 0 and way.y < 0)
		for side: float in [-1, 1]:
			pen.limb(at + _at(0, -6), at + _at(side * 3, -6), at + _at(side * 5, -2.5), 1.4, 0.5, _color("dark"), false, false)


func _mushrooms(pen: PuppetPen) -> void:
	for i in 6:
		var way := Vector2.from_angle(i * TAU / 6.0 + 0.5) * Vector2(18, 8)
		var big := _random.randf_range(0.8, 1.25)
		var x := way.x + _off(1.5)
		var foot := -way.y + 2.0
		pen.contact(Vector2(x, -foot), Vector2(8, 3) * big, 0.32)
		pen.group(_at(0, 0, way.y * 3.0))
		pen.limb(_at(x, foot + 1), _at(x, foot + 5 * big), _at(x + _off(1), foot + 9 * big), 2.8 * big, 2.2 * big, _color("stem"))
		pen.group(_at(0, 0, way.y * 3.0 + 1.0))
		pen.limb(_at(x - 4.5 * big, foot + 10 * big), _at(x, foot + 16 * big), _at(x + 4.5 * big, foot + 10 * big), 3.4 * big, 3.4 * big, _color("color"))
		pen.ball(_at(x, foot + 12 * big), Vector3(6.0, 4.4, 1) * big, _color("color"), false, false)
		for spot: Vector2 in [Vector2(-3.2, 12.0), Vector2(1.0, 14.6), Vector2(4.4, 11.0)]:
			pen.ellipse(Vector2(x + spot.x * big, -foot - spot.y * big), Vector2(1.5, 1.2) * big, _color("light"))
