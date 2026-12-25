class_name BuildingPuppet
extends SceneryPuppet
## The buildings of the eight races, drawn by code. A building is the plan of
## its kind (an inn, a tower...) built in the style of its race: both come from
## client/data/buildings_cartoon.json, so a new race is only a new card.
##
## Here x goes to the right and y up, in pixels of the world, from the middle of
## the near edge of what it occupies. Things are drawn from back to front.
##
## What shines (windows, fires) is a second drawing on top of the first: the
## night does not darken it.

const BUILDINGS := "res://data/buildings_cartoon.json"
const PREFIX := "building."
const EAVES := 8.0  # how far a roof goes past its wall
const DEEP := 20.0  # how much of a roof that goes away from us is seen
const DARK := Color("33253f")  # indoors
const GOODS: Array[Color] = [Color("e8504a"), Color("5fc05a"), Color("ffd34d"), Color("5a8ff0"), Color("b86ae0")]

static var _kinds := {}
static var _races := {}
static var _built := {}  # art -> Built
static var _shining: Shader

var _kind := {}
var _race := {}
var _roof := {}
var _lights: PuppetPen  # what shines
var _layer := 0
var _plain := false  # the volume of now goes without marks: it is far or there are many
var _shine: Drawing
var _lamps: Lamps


## A building ready for the graphics card, shared by all those that are equal.
class Built extends RefCounted:
	var body: Drawing
	var lights: Drawing
	var size: Vector2


## The second drawing: what the night does not darken.
class Lamps extends Node2D:
	var mesh: ArrayMesh

	func _draw() -> void:
		draw_mesh(mesh, null)


static func _read() -> void:
	if not _kinds.is_empty():
		return
	var read: Dictionary = JSON.parse_string(FileAccess.get_file_as_string(BUILDINGS))
	_kinds = read["kinds"]
	for race: String in read["races"]:
		var card := painted(read["races"][race])
		for field: String in card:
			if card[field] is Dictionary:
				card[field] = painted(card[field])
		_races[race] = card


## Every building there is: "building.<race>@<kind>".
static func arts() -> PackedStringArray:
	_read()
	var all := PackedStringArray()
	for race: String in _races:
		for kind: String in _kinds:
			all.append("%s%s@%s" % [PREFIX, race, kind])
	return all


static func has_card(art: String) -> bool:
	_read()
	var names := art.trim_prefix(PREFIX).split("@")
	return art.begins_with(PREFIX) and names.size() == 2 and _races.has(names[0]) and _kinds.has(names[1])


## All the equal ones look the same: they have to fit what they occupy.
func setup(art: String, _place := Vector2.ZERO) -> void:
	_read()
	var names := art.trim_prefix(PREFIX).split("@")
	_race = _races[names[0]]
	_kind = _kinds[names[1]]
	_roof = _race.get("grand_roof", _race["roof"]) if _kind.get("grand", false) else _race["roof"]
	if not _built.has(art):
		_built[art] = _make()
	var built: Built = _built[art]
	_drawing = built.body
	_shine = built.lights
	body_size = built.size
	material = _drawing.plain
	_mesh = _drawing.mesh
	RenderingServer.canvas_item_set_custom_rect(get_canvas_item(), true, reach())
	if _lamps == null:
		_lamps = Lamps.new()
		add_child(_lamps)
	_lamps.mesh = _shine.mesh
	_lamps.material = _shine.plain
	RenderingServer.canvas_item_set_custom_rect(_lamps.get_canvas_item(), true, reach())
	queue_redraw()


func cast_shadow_in(layer: Node, body: Node2D = self) -> void:
	super(layer, body)
	_lamps.material = _shine.in_world


func light_height() -> float:
	return _kind["light_height"]


func _make() -> Built:
	var built := Built.new()
	built.body = _draw_variant()
	built.size = _size_of(_pen)
	built.lights = Drawing.new()
	built.lights.mesh = PuppetPen.mesh_for(_lights.part_count())
	built.lights.plain = _shining_material(false)
	built.lights.in_world = _shining_material(true)
	return built


func _shining_material(in_world: bool) -> ShaderMaterial:
	if _shining == null:  # the same shader, out of reach of the night
		_shining = Shader.new()
		_shining.code = PuppetPen.SHADER.code.replace("shader_type canvas_item;", "shader_type canvas_item;\nrender_mode unshaded;")
	var made := ShaderMaterial.new()
	made.shader = _shining
	made.set_shader_parameter("in_world", in_world)
	_lights.show_on(made)
	return made


## Width (the same to both sides) and height of what is drawn.
static func _size_of(pen: PuppetPen) -> Vector2:
	var most := Vector2.ZERO
	for i in range(0, pen.parts.size(), PuppetPen.NUMBERS):
		var a := pen.parts[i]
		var b := pen.parts[i + 1]
		var c := pen.parts[i + 2]
		var kind := int(pen.parts[i + 3].x)
		var line := pen.parts[i + 3].y
		var up := -1.0 if kind in [PuppetPen.Kind.FLAT_LIMB, PuppetPen.Kind.ELLIPSE] else 1.0
		var points: Array[Vector2] = []
		match kind:
			PuppetPen.Kind.LIMB, PuppetPen.Kind.FLAT_LIMB:
				points = [Vector2(absf(a.x) + a.w, a.y * up + a.w), Vector2(absf(c.x) + b.w, c.y * up + b.w)]
			PuppetPen.Kind.SLAB:
				points = [Vector2(absf(a.x), a.y), Vector2(absf(b.x), b.y), Vector2(absf(c.x), c.y)]
			PuppetPen.Kind.BALL, PuppetPen.Kind.ELLIPSE:
				points = [Vector2(absf(a.x) + b.x, a.y * up + b.y)]
		for point in points:
			most = most.max(point + Vector2(line, line))
	return Vector2(most.x * 2.0, most.y)


# --- The whole building -----------------------------------------------------

## Works out both drawings.
func pose() -> PuppetPen:
	super()
	_lights.finish()
	return _pen


func build(pen: PuppetPen) -> void:
	_layer = 0
	_lights = PuppetPen.new()
	_lights.group(Vector3.ZERO)
	var wide := 0.0
	for volume: Dictionary in _kind["volumes"]:
		wide = maxf(wide, absf(volume["x"]) + volume.get("plinth", volume["wide"]) / 2.0)
	pen.contact(Vector2(0, -2), Vector2(wide + 14, 13), 0.5)
	for volume: Dictionary in _kind["volumes"]:
		_volume(pen, volume)
	for place: Array in _kind.get("banners", []):
		_banner(pen, place[0], place[1])
	if _kind.has("emblem"):
		_emblem(pen, _kind["emblem"][0], _kind["emblem"][1], _kind["emblem"][2])
	for place: Array in _kind.get("windows", []):
		_window(pen, place[0], place[1], 0.72 if place.size() > 2 else 1.0)
	if _kind.has("stall"):
		_stall(pen, _kind["stall"][0], _kind["stall"][1])
	if _kind.has("craft"):
		call("_craft_" + String(_race["craft"]), pen, _kind["craft"][0], _kind["craft"][1])
	_door(pen, _kind["door"][0], _kind["door"][1], _kind["door"][2])
	if _kind.has("lantern"):
		_lantern(pen, _kind["lantern"][0], _kind["lantern"][1])
	if _kind.has("sign"):
		_sign(pen, _kind["sign"][0], _kind["sign"][1], _kind["sign"][2])
	for x: float in _kind.get("braziers", []):
		_brazier(pen, x)
	if _kind.has("yard"):
		call("_yard_" + String(_race["yard"]), pen, _kind["yard"])
	if _kind.has("barrels"):
		_barrel(pen, _kind["barrels"] - 17.0, 0.0)
		_barrel(pen, _kind["barrels"], -3.0)
	if _kind.has("anvil"):
		_anvil(pen, _kind["anvil"])


## A body with its walls and its roof.
func _volume(pen: PuppetPen, volume: Dictionary) -> void:
	var x: float = volume["x"]
	var half: float = volume["wide"] / 2.0
	var foot: float = volume.get("foot", 0.0)
	var top: float = foot + volume["wall"]
	_plain = volume.get("plain", false)
	if volume.has("chimney"):
		_chimney(pen, volume["chimney"], top - 4, top + _roof["rise"], volume.get("stack", false))
	match String(volume["roof"]):
		"side":
			var form: String = _roof["form"]
			if form in ["round", "hull", "tents"]:  # their lower part is hidden by the wall
				call("_roof_" + form, pen, x, half, top)
			_wall(pen, volume, x, half, foot, top)
			if form not in ["round", "hull", "tents"]:
				call("_roof_" + form, pen, x, half, top)
			_hem(pen, x, half, top)
		"gable":
			_gable(pen, volume, x, half, foot, top)
		"spire":
			_spire(pen, volume, x, half, foot, top)
		_:
			_wall(pen, volume, x, half, foot, top)
	if volume.get("ledge", false):
		_next(pen)
		_box(pen, x, top - 5, half * 2 + 24, 10, 3, _race["wall"]["base"])
		for side: float in [-0.7, 0.0, 0.7]:
			_line(pen, Vector2(x + side * half, top - 9), Vector2(x + side * half, top - 5), 3.5, _race["wall"]["base"])


# --- Strokes ----------------------------------------------------------------

## What is drawn from now on goes in front, with its own outline.
func _next(pen: PuppetPen) -> void:
	_layer += 1
	pen.group(Vector3.ZERO, _layer)


## A board: [param x] is its middle and [param y] its foot.
func _box(pen: PuppetPen, x: float, y: float, wide: float, tall: float, corner: float, color: Color, outlined := true) -> void:
	pen.slab(_at(x - wide / 2, y), _at(x - wide / 2, y + tall), _at(x + wide / 2, y + tall), minf(corner, minf(wide, tall) / 2), color, outlined)


## A board with its two upper corners so round that they need help: a board has
## few points for each one, and a ball on top fills in what is missing.
func _dome(pen: PuppetPen, x: float, y: float, wide: float, tall: float, corner: float, color: Color) -> void:
	_box(pen, x, y, wide, tall, corner, color)
	for side: float in [-1.0, 1.0]:
		_spot(pen, x + side * (wide / 2 - corner), y + tall - corner, Vector2(corner, corner), color, true)


## A triangle that points up. It is a diamond: the lower half has to be hidden.
func _peak(pen: PuppetPen, x: float, y: float, half: float, tall: float, color: Color, outlined := true) -> void:
	pen.slab(_at(x - half, y), _at(x, y + tall), _at(x + half, y), 2.5, color, outlined)


## The right side of a triangle, away from the light.
func _peak_shade(pen: PuppetPen, x: float, y: float, half: float, tall: float, color: Color) -> void:
	for strip: Vector2 in [Vector2(0.62, 0.29), Vector2(0.9, 0.07)]:  # where its middle is, and its width
		_curve(pen, Vector2(x + half * strip.x, y + 5), Vector2(x + half * strip.x * 0.5, y + tall * 0.5 + 2), Vector2(x + 1, y + tall - 5), half * strip.y, 0.5, color, false)


func _line(pen: PuppetPen, from: Vector2, to: Vector2, width: float, color: Color, outlined := true) -> void:
	var middle := (from + to) / 2
	pen.limb(_at(from.x, from.y), _at(middle.x, middle.y), _at(to.x, to.y), width, width, color, false, outlined)


func _curve(pen: PuppetPen, from: Vector2, bend: Vector2, to: Vector2, start: float, end: float, color: Color, outlined := true) -> void:
	pen.limb(_at(from.x, from.y), _at(bend.x, bend.y), _at(to.x, to.y), start, end, color, false, outlined)


func _spot(pen: PuppetPen, x: float, y: float, radii: Vector2, color: Color, outlined := false, shaded := false) -> void:
	pen.ellipse(Vector2(x, -y), radii, color, 0.0, shaded, outlined)


## A small smile: a tile, a leaf, a tuft of straw.
func _scale(pen: PuppetPen, x: float, y: float, wide: float, color: Color) -> void:
	_curve(pen, Vector2(x - wide, y), Vector2(x, y - wide * 1.1), Vector2(x + wide, y), 1.1, 1.1, color, false)


# --- Walls ------------------------------------------------------------------

func _wall(pen: PuppetPen, volume: Dictionary, x: float, half: float, foot: float, top: float) -> void:
	var skin: Dictionary = _race["wall"]
	_next(pen)
	if volume.get("open", false):
		_shed(pen, x, half, top)
		return
	_box(pen, x, foot, half * 2, top - foot, 3, skin["color"])
	_dress_wall(pen, volume, x, half, foot, top)


## The shade, the foot of stone and the marks of the material.
func _dress_wall(pen: PuppetPen, volume: Dictionary, x: float, half: float, foot: float, top: float) -> void:
	var skin: Dictionary = _race["wall"]
	var shade := _shade_width(half)
	_box(pen, x + half - shade / 2, foot, shade, top - foot, 2, _shaded(skin["color"]), false)
	if not _plain:
		call("_wall_" + String(skin["texture"]), pen, x, half, foot, top, skin["mark"])
	if foot == 0.0:
		_box(pen, x, 0, volume.get("plinth", half * 2 + 5), 14 if volume.has("plinth") else 8, 3, skin["base"], volume.has("plinth"))
	if volume.has("floor"):
		_box(pen, x, volume["floor"], half * 2, 6, 1, skin["mark"], false)


func _shade_width(half: float) -> float:
	return minf(half * 0.24, 13.0)


func _shaded(color: Color) -> Color:
	return color * Color(0.84, 0.76, 0.85)


## Beams, with two braces.
func _wall_timber(pen: PuppetPen, x: float, half: float, foot: float, top: float, mark: Color) -> void:
	for side: float in [-1.0, 1.0]:
		_box(pen, x + side * (half - 3), foot, 6, top - foot, 1, mark, false)
	_box(pen, x, top - 9, half * 2, 5, 1, mark, false)
	if half > 30:
		for side: float in [-1.0, 1.0]:
			_line(pen, Vector2(x + side * (half - 5), top - 24), Vector2(x + side * (half - 20), top - 7), 2.2, mark, false)


## A few loose blocks say stone better than all of them.
func _wall_stone(pen: PuppetPen, x: float, half: float, foot: float, top: float, mark: Color) -> void:
	var tall := top - foot
	for place: Vector2 in [Vector2(-0.72, 0.78), Vector2(-0.8, 0.36), Vector2(0.1, 0.86), Vector2(0.72, 0.62), Vector2(0.62, 0.24)]:
		_box(pen, x + place.x * half, foot + place.y * tall - 4, minf(15, half * 0.36), 7, 2.5, mark.lerp(_race["wall"]["color"], 0.35), false)


func _wall_marble(pen: PuppetPen, x: float, half: float, foot: float, top: float, mark: Color) -> void:
	_wall_stone(pen, x, half, foot, top, mark)
	for side: float in [-1.0, 1.0]:  # a column at each corner
		_box(pen, x + side * (half - 4), foot, 8, top - foot, 2, Color.WHITE if side < 0 else mark, false)


func _wall_brick(pen: PuppetPen, x: float, half: float, foot: float, top: float, mark: Color) -> void:
	var tall := top - foot
	for place: Vector2 in [Vector2(-0.74, 0.82), Vector2(-0.6, 0.71), Vector2(-0.8, 0.3), Vector2(0.12, 0.8), Vector2(0.74, 0.7), Vector2(0.6, 0.59), Vector2(0.7, 0.24)]:
		_box(pen, x + place.x * half, foot + place.y * tall - 3, 11, 5, 1.2, mark, false)


func _wall_planks(pen: PuppetPen, x: float, half: float, foot: float, top: float, mark: Color) -> void:
	var count := maxi(3, roundi(half / 13.0))
	for i in range(1, count):
		var at := x - half + i * half * 2 / count
		_line(pen, Vector2(at, foot + 3), Vector2(at, top - 3), 0.9, mark, false)
	_box(pen, x, top - 11, half * 2, 5, 1, _race["trim"], false)


func _wall_logs(pen: PuppetPen, x: float, half: float, foot: float, top: float, mark: Color) -> void:
	var count := floori((top - foot - 8) / 13.0)
	for i in range(1, count + 1):
		_line(pen, Vector2(x - half + 2, foot + 6 + i * 13), Vector2(x + half - 2, foot + 6 + i * 13), 1.0, mark, false)
	for i in count:  # the ends stick out
		if i % 3 == 0:
			for side: float in [-1.0, 1.0]:
				_spot(pen, x + side * (half - 1), foot + 13 + i * 13, Vector2(5, 5.5), Color("e0ac70"), true)


## The boards of a ship, some of them loose.
func _wall_wreck(pen: PuppetPen, x: float, half: float, foot: float, top: float, mark: Color) -> void:
	var count := floori((top - foot) / 17.0)
	for i in range(1, count):
		var y := foot + 4 + i * 17
		_curve(pen, Vector2(x - half + 3, y + 2), Vector2(x, y - 3), Vector2(x + half - 3, y + 2), 0.9, 0.9, mark, false)
	_line(pen, Vector2(x - half + 7, foot + 14), Vector2(x - half + 28, top - 24), 3.6, _race["wall"]["color"].lightened(0.14), false)


## Open to the front: posts and what is worked on inside.
func _shed(pen: PuppetPen, x: float, half: float, top: float) -> void:
	_box(pen, x, 0, half * 2, top, 3, _shaded(_race["wall"]["mark"]))
	_box(pen, x, 6, half * 2 - 8, top - 6, 2, DARK, false)
	_box(pen, x, 0, half * 2 - 4, 8, 3, _race["wall"]["base"], false)
	_next(pen)
	_box(pen, x + half - 4, 0, 9, top, 2, _race["door"]["frame"])


# --- Roofs seen from the side of their eaves ---------------------------------

## A slope that gets narrower towards the top: two leaning boards.
func _slope(pen: PuppetPen, x: float, y: float, half: float, tall: float, inset: float, color: Color) -> void:
	pen.slab(_at(x - half, y), _at(x - half + inset, y + tall), _at(x + half - inset, y + tall), 4, color)
	pen.slab(_at(x + half, y), _at(x + half - inset, y + tall), _at(x - half + inset, y + tall), 4, color)
	pen.slab(_at(x + half - 15, y), _at(x + half - inset - 15, y + tall), _at(x + half - inset, y + tall), 3, _shaded(color), false)


func _roof_slope(pen: PuppetPen, x: float, half: float, top: float) -> void:
	_next(pen)
	_slope(pen, x, top - 5, half + EAVES, _roof["rise"], 8, _roof["color"])
	_cover(pen, x, half, top, _roof["rise"])


## Between two walls of stone with steps.
func _roof_stepped(pen: PuppetPen, x: float, half: float, top: float) -> void:
	var tall: float = _roof["rise"]
	_next(pen)
	_slope(pen, x, top - 5, half + 2, tall, 0, _roof["color"])
	_cover(pen, x, half - 8, top, tall)
	if _plain:
		return
	for side: float in [-1.0, 1.0]:
		_next(pen)
		var color: Color = _race["wall"]["color"] if side < 0 else _shaded(_race["wall"]["color"])
		_box(pen, x + side * (half + 1), top - 8, 13, tall + 14, 3, color)
		_box(pen, x + side * (half + 1), top + tall + 2, 19, 8, 3, _race["wall"]["base"])


## Tall, and with the tips of the eaves turned up.
func _roof_flare(pen: PuppetPen, x: float, half: float, top: float) -> void:
	_next(pen)
	_slope(pen, x, top - 3, half + 2, _roof["rise"], minf(half * 0.42, 22), _roof["color"])
	_cover(pen, x, half - 8, top, _roof["rise"])
	if _plain:
		return
	for side: float in [-1.0, 1.0]:
		_finial(pen, x + side * (half - minf(half * 0.42, 22)), top + _roof["rise"] - 5)


func _roof_round(pen: PuppetPen, x: float, half: float, top: float) -> void:
	var tall: float = _roof["rise"]
	var corner := minf(tall * 0.86, half * 0.8)
	_next(pen)
	_dome(pen, x, top - corner, half * 2 + 10, tall + corner, corner, _roof["color"])
	_curve(pen, Vector2(x - half + 8, top + tall * 0.42), Vector2(x - half + 12, top + tall * 0.76), Vector2(x - half + 32, top + tall - 9), 2.0, 2.6, _roof["color"].lightened(0.25), false)
	_curve(pen, Vector2(x + half - 3, top), Vector2(x + half - 2, top + tall * 0.6), Vector2(x + half - 20, top + tall - 9), 5.5, 2.5, _shaded(_roof["color"]), false)
	_cover(pen, x, half - 8, top, tall)


## A ship upside down: its keel is the ridge and its bow sticks out.
func _roof_hull(pen: PuppetPen, x: float, half: float, top: float) -> void:
	var tall: float = _roof["rise"]
	_next(pen)
	_curve(pen, Vector2(x - half + 12, top + tall - 3), Vector2(x + half * 0.5, top + tall + 9), Vector2(x + half + 7, top + tall * 0.3), 4.5, 4.0, _roof["mark"])
	_next(pen)
	pen.slab(_at(x - half - 5, top - 30), _at(x - half - 5, top + tall - 2), _at(x + half - 14, top + tall - 2), 12, _roof["color"])
	_spot(pen, x + half - 34, top - 4, Vector2(39, tall + 2), _roof["color"], true, true)
	_cover(pen, x, half - 8, top, tall)


## Hides over crossed poles.
func _roof_tents(pen: PuppetPen, x: float, half: float, top: float) -> void:
	var count := maxi(1, roundi(half / 34.0))
	var each := (half + 2) / count
	for i in count:
		var at := x - half - 2 + each * (i * 2 + 1)
		var tall: float = _roof["rise"] * (1.0 if i % 2 == 0 else 0.86)
		_tent(pen, at, top - 6, each + 3, tall, count < 3)


func _tent(pen: PuppetPen, x: float, y: float, half: float, tall: float, stitched: bool) -> void:
	_next(pen)
	for side: float in [-1.0, 1.0]:
		_line(pen, Vector2(x - side * 3, y + tall - 8), Vector2(x + side * 8, y + tall + 13), 1.9, _roof["mark"])
	_next(pen)
	_peak(pen, x, y, half, tall, _roof["color"])
	_peak_shade(pen, x, y, half, tall, _shaded(_roof["color"]))
	if stitched:
		_line(pen, Vector2(x - half * 0.1, y + tall * 0.68), Vector2(x - half * 0.32, y + 7), 0.9, _roof["mark"], false)
		for i in 2:
			var at := Vector2(x - half * (0.17 + i * 0.1), y + tall * (0.52 - i * 0.26))
			_line(pen, at + Vector2(-4, -1), at + Vector2(4, 1), 0.9, _roof["mark"], false)


## An awning over the whole house, with a little tent on top.
func _roof_canvas(pen: PuppetPen, x: float, half: float, top: float) -> void:
	var tall: float = _roof["rise"]
	_next(pen)
	_finial(pen, x - half * 0.2, top + tall + 32)
	_striped_peak(pen, x - half * 0.2, top + tall - 5, minf(half * 0.55, 34), 38, _race["accent"])
	_next(pen)
	_slope(pen, x, top - 3, half + EAVES, tall, 8, _roof["color"])
	_cover(pen, x, half, top, tall)


func _striped_peak(pen: PuppetPen, x: float, y: float, half: float, tall: float, color: Color) -> void:
	_next(pen)
	_peak(pen, x, y, half, tall, Color("fff3df"))
	pen.slab(_at(x - half * 0.36, y), _at(x, y + tall - 2), _at(x + half * 0.36, y), 1, color, false)
	for side: float in [-1.0, 1.0]:
		pen.limb(_at(x + side * half * 0.84, y + 2), _at(x + side * half * 0.5, y + tall * 0.42), _at(x + side, y + tall - 5), half * 0.11, 0.8, color, false, false)


## The marks of the material on a slope that starts at [param top].
func _cover(pen: PuppetPen, x: float, half: float, top: float, tall: float) -> void:
	if _plain and _roof["texture"] != "stripes":
		return
	var mark: Color = _roof["mark"]
	match String(_roof["texture"]):
		"stripes":
			var count := roundi(half / (15.0 if _plain else 11.0)) | 1
			var each := (half + EAVES) * 2 / count
			for i in range(0, count, 2):
				var at := x - half - EAVES + each * (i + 0.5)
				var lean := -8.0 * (at - x) / (half + EAVES)
				pen.slab(_at(at - each / 2, top - 2), _at(at - each / 2 + lean, top + tall - 4), _at(at + each / 2 + lean, top + tall - 4), 1, mark, false)
		"plates":
			for i in range(-1, 2):
				_line(pen, Vector2(x + i * half * 0.5, top), Vector2(x + i * half * 0.44, top + tall - 4), 1.1, mark, false)
			_line(pen, Vector2(x - half * 0.8, top + tall * 0.45), Vector2(x + half * 0.8, top + tall * 0.45), 1.0, mark, false)
		"strakes":
			for i in 3:
				var y := top + tall * (0.2 + i * 0.25)
				_curve(pen, Vector2(x - half - 6 + i, y), Vector2(x + half * 0.4, y + 3), Vector2(x + half - 4 - i * 7, y - 9), 1.0, 1.0, mark, false)
			_box(pen, x - half * 0.3, top + tall * 0.24, 22, 10, 2, _roof["color"].lightened(0.16), false)
		"turf":
			for place: Vector2 in [Vector2(-0.5, 0.35), Vector2(0.1, 0.62), Vector2(0.55, 0.3)]:
				_scale(pen, x + place.x * half, top + place.y * tall, 5, mark)
			_mushroom(pen, x - half * 0.12, top + tall * 0.3)
		_:  # thatch, scales and leaves: rows of the same mark
			var wide := 5.0 if _roof["texture"] == "thatch" else 6.5
			for row in 3:
				var count := maxi(2, roundi(half / 26.0)) - row % 2
				for i in count:
					var at := x - half * 0.1 + (i - (count - 1) / 2.0) * half * 1.7 / maxf(count, 2.0)
					_scale(pen, at, top + tall * (0.3 + row * 0.24), wide, mark)
			if tall > 40:
				_line(pen, Vector2(x - half + 12, top + tall - 11), Vector2(x - half * 0.35, top + tall - 11), 1.7, _roof["color"].lightened(0.3), false)


## The edge of the eaves, over the wall.
func _hem(pen: PuppetPen, x: float, half: float, top: float) -> void:
	var hem: Color = _roof["hem"]
	var out := half + EAVES
	_next(pen)
	match String(_roof["texture"]):
		"thatch":
			_line(pen, Vector2(x - out + 3, top - 4), Vector2(x + out - 3, top - 4), 5.5, hem)
			for i in 4:
				var at := x + (i - 1.5) * half * 0.48
				_line(pen, Vector2(at, top - 7), Vector2(at + 1, top - 2), 0.9, _roof["mark"], false)
		"leaves":
			for side: float in [-1.0, 1.0]:
				_curve(pen, Vector2(x, top - 3), Vector2(x + side * half * 0.8, top - 5), Vector2(x + side * (out + 1), top + 6), 4.5, 1.6, hem)
		"turf":
			_line(pen, Vector2(x - out + 4, top - 3), Vector2(x + out - 4, top - 3), 5.0, hem)
			var count := clampi(roundi(half / 13.0), 3, 5)
			for i in count:
				var at := x + (i - (count - 1) / 2.0) * out * 1.72 / count
				_spot(pen, at, top - 7, Vector2(9.5, [6.0, 8.5][i % 2]), hem, true)
		"stripes":
			var count := roundi(half / (15.0 if _plain else 11.0)) | 1
			var each := out * 2 / count
			for i in count:
				_spot(pen, x - out + each * (i + 0.5), top - 4, Vector2(each / 2, 6), hem if i % 2 == 0 else _roof["color"], true)
		"hide":
			_line(pen, Vector2(x - out + 2, top - 4), Vector2(x + out - 2, top - 4), 3.2, _roof["mark"])
			for i in 0 if _plain else 5:
				var at := x + (i - 2) * half * 0.46
				_curve(pen, Vector2(at, top - 5), Vector2(at, top - 9), Vector2(at + 2, top - 13), 2.6, 0.6, hem)
		_:
			_line(pen, Vector2(x - out + 4, top - 4), Vector2(x + out - 4, top - 4), 3.8, hem)


# --- Roofs with their gable to the front, and those of the towers ------------

func _gable(pen: PuppetPen, volume: Dictionary, x: float, half: float, foot: float, top: float) -> void:
	if String(_roof["form"]) in ["round", "hull"]:
		_arched_gable(pen, volume, x, half, foot, top)
		return
	var tall: float = half * _roof["pitch"]
	var out := half + EAVES
	var tip := top + tall + 9
	var low: float = tip - out * _roof["pitch"]
	if _kind.get("finial", false) or _roof["form"] in ["tents", "flare"]:
		_finial(pen, x, tip + DEEP - 5)
	_next(pen)
	for side: float in [-1.0, 1.0]:  # the two slopes, that go away from us
		var color: Color = _roof["color"] if side < 0 else _shaded(_roof["color"])
		pen.slab(_at(x + side * out, low), _at(x, tip), _at(x, tip + DEEP), 2, color)
		_line(pen, Vector2(x + side * (out - 2), low + DEEP - 2), Vector2(x, tip + DEEP - 2), 2.0, color)
		for i in 2:
			var along := 0.3 + i * 0.36
			var at := Vector2(x + side * out * (1 - along), lerpf(low, tip, along) + DEEP * 0.6)
			if _roof["texture"] == "stripes":
				var from := Vector2(x + side * out * (1 - along), lerpf(low, tip, along))
				pen.slab(_at(from.x, from.y), _at(from.x, from.y + DEEP - 1), _at(from.x - side * out * 0.18, from.y + DEEP - 1 + out * 0.18 * _roof["pitch"]), 0.5, _roof["mark"], false)
			else:
				_scale(pen, at.x, at.y, 5, _roof["mark"])
	_next(pen)
	_box(pen, x, foot, half * 2, top - foot, 3, _race["wall"]["color"])
	_peak(pen, x, top - 1, half, tall, _race["wall"]["color"])
	var shade := _shade_width(half)
	pen.slab(_at(x + half - shade, top - 2), _at(x, top + (half - shade) * _roof["pitch"]), _at(x + shade, top + (half - shade) * _roof["pitch"]), 0.5, _shaded(_race["wall"]["color"]), false)
	_dress_wall(pen, volume, x, half, foot, top)
	_next(pen)
	for side: float in [-1.0, 1.0]:  # the boards at the edge
		_line(pen, Vector2(x + side * (out - 2), low + 1), Vector2(x, tip - 2), 4.5, _roof["hem"])


func _arched_gable(pen: PuppetPen, volume: Dictionary, x: float, half: float, foot: float, top: float) -> void:
	var tall: float = half * _roof["pitch"]
	var corner := half * 0.92
	if _kind.get("finial", false) or _roof["form"] == "hull":
		_finial(pen, x, top + tall + DEEP + 4)
	_next(pen)
	_dome(pen, x, top - corner, half * 2 + 14, tall + corner + DEEP + 8, corner, _roof["color"])
	_curve(pen, Vector2(x - half * 0.62, top + tall * 0.86 + 6), Vector2(x - half * 0.4, top + tall + 14), Vector2(x - half * 0.1, top + tall + 18), 2.0, 2.4, _roof["color"].lightened(0.25), false)
	for side: float in [-1.0, 1.0]:
		_line(pen, Vector2(x + side * half * 0.3, top + tall + 8), Vector2(x + side * half * 0.26, top + tall + 22), 1.1, _roof["mark"], false)
	_next(pen)
	_dome(pen, x, top - corner, half * 2 + 13, tall + corner + 8, corner, _roof["hem"])
	_next(pen)
	_box(pen, x, foot, half * 2, top - foot, 3, _race["wall"]["color"])
	_dome(pen, x, top - corner, half * 2, tall + corner, corner, _race["wall"]["color"])
	_dress_wall(pen, volume, x, half, foot, top)
	var shade := _shade_width(half) / 2
	_curve(pen, Vector2(x + half - shade, top - shade), Vector2(x + half - shade, top + tall * 0.55), Vector2(x + half * 0.5, top + tall * 0.84), shade, 1.5, _shaded(_race["wall"]["color"]), false)


func _spire(pen: PuppetPen, volume: Dictionary, x: float, half: float, foot: float, top: float) -> void:
	var out := half + 7
	if _race["spire"] == "cone":
		out = half + 4  # the hem covers the rest
	var tall: float = out * _race["spire_pitch"]
	match String(_race["spire"]):
		"cone":
			_finial(pen, x, top + tall - 8)
			if _roof["form"] == "tents":
				_tent(pen, x, top - 3, out, tall, half > 30)
			elif _roof["form"] == "canvas":
				_striped_peak(pen, x, top - 3, out, tall, _roof["mark"])
			else:
				_next(pen)
				_peak(pen, x, top - 3, out, tall, _roof["color"])
				_peak_shade(pen, x, top - 3, out, tall, _shaded(_roof["color"]))
				for place: Vector2 in [] if _plain else [Vector2(-0.4, 0.22), Vector2(0.1, 0.2), Vector2(-0.12, 0.5)]:
					_scale(pen, x + place.x * out, top + place.y * tall, 4.5 if half < 30 else 6.5, _roof["mark"])
		"dome":
			_finial(pen, x, top + tall - 8)
			_next(pen)
			_spot(pen, x, top - 2, Vector2(out, tall), _roof["color"], true, true)
			_curve(pen, Vector2(x - out * 0.7, top + tall * 0.42), Vector2(x - out * 0.55, top + tall * 0.75), Vector2(x - out * 0.2, top + tall * 0.84), 1.8, 2.4, _roof["color"].lightened(0.25), false)
			if half > 30:
				_cover(pen, x, half * 0.8, top, tall * 0.9)
	_wall(pen, volume, x, half, foot, top)
	if _race["spire"] == "battlements":
		_next(pen)
		_box(pen, x, top - 4, half * 2 + 10, 9, 2, _race["wall"]["base"])
		var count := 3 if half < 30 else 4
		var each := (half * 2 + 10) / (count * 2 - 1)
		for i in count:
			_box(pen, x - half - 5 + each * (i * 2 + 0.5), top, each, 17, 2, _race["wall"]["color"])
	else:
		_hem(pen, x, half - 1, top)


# --- What roofs carry ---------------------------------------------------------

## The big one of a workshop is called a stack.
func _chimney(pen: PuppetPen, x: float, foot: float, top: float, stack: bool) -> void:
	var wide := 26.0 if stack else 15.0
	var tall := 34.0 if stack else 15.0
	var color: Color = _race["wall"]["base"]
	_next(pen)
	_box(pen, x, foot, wide, top - foot + tall, 2, color)
	_box(pen, x + wide * 0.3, foot, wide * 0.4, top - foot + tall, 1, _shaded(color), false)
	_box(pen, x, top + tall - 3, wide + 7, 8, 3, _race["trim"] if stack else color.lightened(0.15))
	if stack:
		for puff: Vector3 in [Vector3(2, 14, 8), Vector3(12, 25, 10)]:
			pen.group(Vector3.ZERO, 0)
			_spot(pen, x + puff.x, top + tall + puff.y, Vector2(puff.z, puff.z * 0.86), Color("e9e4ee"), true, true)


## What crowns a roof: each race has its own.
func _finial(pen: PuppetPen, x: float, y: float) -> void:
	_next(pen)
	match String(_race["finial"]):
		"flag":
			_line(pen, Vector2(x, y), Vector2(x, y + 30), 1.3, _race["door"]["frame"])
			_curve(pen, Vector2(x + 2, y + 25), Vector2(x + 9, y + 29), Vector2(x + 19, y + 22), 4.8, 1.6, _race["accent"])
		"crystal":
			_line(pen, Vector2(x, y), Vector2(x, y + 11), 1.4, Color("d5cfe2"))
			pen.slab(_at(x - 4, y + 16), _at(x, y + 24), _at(x + 4, y + 16), 0.8, _race["trim"])
		"bulb":
			_line(pen, Vector2(x, y), Vector2(x, y + 12), 1.8, _race["trim"])
			_spot(pen, x, y + 16, Vector2(6, 6), _race["trim"], true, true)
		"mast":
			_line(pen, Vector2(x, y - 4), Vector2(x, y + 38), 2.0, _roof["mark"])
			_box(pen, x, y + 17, 27, 15, 1, _race["accent"])  # what is left of a sail
			for tail: Vector2 in [Vector2(-9, 7), Vector2(9, 11)]:
				_curve(pen, Vector2(x + tail.x, y + 18), Vector2(x + tail.x + 1, y + 14), Vector2(x + tail.x - 2, y + tail.y), 4.4, 1.0, _race["accent"])
			_line(pen, Vector2(x - 16, y + 33), Vector2(x + 16, y + 33), 1.8, _roof["mark"])


func _mushroom(pen: PuppetPen, x: float, y: float) -> void:
	_line(pen, Vector2(x, y), Vector2(x, y + 5), 2.0, Color("fbf0dc"))
	_spot(pen, x, y + 8, Vector2(6.5, 4.5), Color("e8504a"), true)
	_spot(pen, x - 2, y + 9, Vector2(1.5, 1.2), Color.WHITE)


# --- Doors and windows --------------------------------------------------------

func _door(pen: PuppetPen, x: float, wide: float, tall: float) -> void:
	var look: Dictionary = _race["door"]
	var leaf: Color = look["color"]
	var round_top: bool = look["shape"] != "square"
	_next(pen)
	for frame: float in [4.5, 0.0]:  # the frame, and the door in it
		var color: Color = look["frame"] if frame > 0 else leaf
		if round_top:
			var arch := wide / 2 + frame
			_box(pen, x, 0, arch * 2, tall - wide / 2, 1, color, frame > 0)
			_spot(pen, x, tall - wide / 2, Vector2(arch, arch), color, frame > 0)
		else:
			_box(pen, x, 0, wide + frame * 2, tall + frame, 3, color, frame > 0)
	for side: float in [-1.0, 1.0]:
		_line(pen, Vector2(x + side * wide / 6, 5), Vector2(x + side * wide / 6, tall - 6), 0.9, leaf.darkened(0.3), false)
	for y: float in [0.24, 0.66]:
		_line(pen, Vector2(x - wide / 2 + 2, tall * y), Vector2(x + wide * 0.22, tall * y), 1.6, look["metal"], false)
	_spot(pen, x + wide * 0.33, tall * 0.42, Vector2(2.4, 2.4), look["metal"])
	_next(pen)
	_box(pen, x, -4, wide + 18, 7, 3, _race["wall"]["base"].lightened(0.2))
	if look.get("tusks", false):
		_next(pen)
		for side: float in [-1.0, 1.0]:
			_curve(pen, Vector2(x + side * (wide / 2 + 8), 2), Vector2(x + side * (wide / 2 + 12), tall * 0.75), Vector2(x + side * 5, tall + 11), 4.5, 1.0, look["metal"])


## Someone is in: the panes are among the things that shine.
func _window(pen: PuppetPen, x: float, y: float, size: float) -> void:
	var look: Dictionary = _race["window"]
	var lamp: Color = look["lamp"]
	var frame: Color = look["frame"]
	var clear := lamp.lerp(Color.WHITE, 0.55)
	_next(pen)
	match String(look["shape"]):
		"round":
			var radius := 11.0 * size
			var middle := y + 11.0
			_spot(pen, x, middle, Vector2(radius + 3.5, radius + 3.5), frame, true, true)
			_spot(_lights, x, middle, Vector2(radius, radius), lamp)
			_spot(_lights, x - radius * 0.35, middle + radius * 0.35, Vector2(radius, radius) * 0.36, clear)
			_line(_lights, Vector2(x, middle - radius), Vector2(x, middle + radius), 1.1, frame, false)
			_line(_lights, Vector2(x - radius, middle), Vector2(x + radius, middle), 1.1, frame, false)
		"arch":
			var half := 8.0 * size
			var tall := 20.0 * size
			_curve(pen, Vector2(x, y + 6), Vector2(x, y + tall * 0.6), Vector2(x, y + tall), half + 3.5, half + 3.0, frame)
			_curve(_lights, Vector2(x, y + 6), Vector2(x, y + tall * 0.6), Vector2(x, y + tall), half, half, lamp, false)
			_curve(_lights, Vector2(x - half * 0.4, y + tall * 0.6), Vector2(x - half * 0.4, y + tall * 0.7), Vector2(x - half * 0.4, y + tall), half * 0.32, half * 0.32, clear, false)
			_line(_lights, Vector2(x, y), Vector2(x, y + tall + half), 1.0, frame, false)
			_next(pen)
			_box(pen, x, y - 4, half * 2 + 12, 5, 2, frame.lightened(0.2))
		"slit":
			for side: float in [-0.5, 0.5]:
				_box(pen, x + side * 17 * size, y, 14 * size, 24 * size, 3, frame)
				_box(_lights, x + side * 17 * size, y + 3, 8 * size, 18 * size, 2, lamp, false)
				_box(_lights, x + side * 17 * size - 1, y + 12 * size, 3 * size, 7 * size, 1, clear, false)
		_:
			var wide := 21.0 * size
			var tall := 22.0 * size
			_box(pen, x, y - 3, wide + 6, tall + 6, 3, frame)
			_box(_lights, x, y, wide, tall, 1.5, lamp, false)
			_box(_lights, x - wide * 0.25, y + tall * 0.55, wide * 0.3, tall * 0.32, 1, clear, false)
			_line(_lights, Vector2(x, y), Vector2(x, y + tall), 1.1, frame, false)
			_line(_lights, Vector2(x - wide / 2, y + tall / 2), Vector2(x + wide / 2, y + tall / 2), 1.1, frame, false)
	_lights.glow(Vector2(x, -y - 11), Vector2(26, 26) * size, Color(lamp, 0.13))


# --- What tells an inn from a shop ---------------------------------------------

## A board that hangs from the wall. No letters: a jug, a hammer or a purse.
func _sign(pen: PuppetPen, x: float, y: float, what: String) -> void:
	_next(pen)
	_line(pen, Vector2(x - 17, y + 17), Vector2(x + 16, y + 17), 1.8, _race["door"]["frame"])
	_next(pen)
	_box(pen, x, y - 17, 32, 31, 5, Color("c98a4e"))
	_box(pen, x, y - 14, 26, 25, 3, Color("fbe9c6"), false)
	_next(pen)
	match what:
		"jug":
			_spot(pen, x + 6, y - 4, Vector2(5, 6), Color("d98c36"), true)
			_spot(pen, x + 6.5, y - 4, Vector2(2, 3), Color("fbe9c6"))
			_box(pen, x - 2, y - 12, 13, 15, 2, Color("f0a63c"))
			_spot(pen, x - 5, y + 4, Vector2(4.5, 3.6), Color.WHITE, true)
			_spot(pen, x + 1, y + 5, Vector2(4.5, 3.6), Color.WHITE, true)
		"hammer":
			_line(pen, Vector2(x - 6, y - 10), Vector2(x + 2, y + 2), 2.0, Color("a5623a"))
			_line(pen, Vector2(x - 4, y + 6), Vector2(x + 7, y - 2), 4.2, Color("8f8aa2"))
		"purse":
			_spot(pen, x, y - 5, Vector2(8.5, 7.5), Color("b8683c"), true, true)
			_curve(pen, Vector2(x - 4, y + 6), Vector2(x, y + 1), Vector2(x + 4, y + 6), 2.0, 2.0, Color("b8683c"))
			_spot(pen, x, y - 5, Vector2(3.6, 3.6), Color("ffd34d"), true)


## A counter with its goods under an awning.
func _stall(pen: PuppetPen, x: float, wide: float) -> void:
	_next(pen)
	_box(pen, x, 10, wide, 48, 2, DARK)
	_box(_lights, x, 28, wide - 8, 18, 2, _race["window"]["lamp"].lerp(Color("c96f3a"), 0.45), false)
	for i in 5:
		var at := x + (i - 2) * wide * 0.18
		_spot(_lights, at, 33, Vector2(7, 7), PuppetPen.INK)
		_spot(_lights, at, 33, Vector2(5.4, 5.4), GOODS[i], false, true)
	_next(pen)
	_box(pen, x, 2, wide + 4, 25, 3, _race["door"]["color"])
	_box(pen, x, 20, wide + 10, 7, 3, _race["door"]["frame"])
	for i in 3:
		_line(pen, Vector2(x + (i - 1) * wide * 0.27, 5), Vector2(x + (i - 1) * wide * 0.27, 17), 0.9, _race["door"]["frame"], false)
	_next(pen)
	var each := (wide + 14) / 6
	for i in 6:
		var color: Color = _race["accent"] if i % 2 == 0 else Color("fff6e4")
		var at := x + (i - 2.5) * each
		pen.slab(_at(at - each / 2, 52), _at(at - each / 2 - (i - 2.5) * 1.6, 71), _at(at + each / 2 - (i - 2.5) * 1.6, 71), 1, color)
		_spot(pen, at, 52, Vector2(each / 2, 6), color, true)


func _banner(pen: PuppetPen, x: float, y: float) -> void:
	_next(pen)
	_box(pen, x, y - 42, 17, 40, 1, _race["accent"])
	_peak(pen, x, y - 42, 8.5, -9, _race["accent"])
	_box(pen, x, y - 25, 7, 7, 3.5, _race["trim"], false)
	_line(pen, Vector2(x - 11, y - 1), Vector2(x + 11, y - 1), 2.0, _race["trim"])


func _lantern(pen: PuppetPen, x: float, y: float) -> void:
	_next(pen)
	_line(pen, Vector2(x, y + 7), Vector2(x, y + 11), 1.2, PuppetPen.INK)
	_box(pen, x, y - 7, 11, 14, 3, _race["door"]["metal"])
	_box(_lights, x, y - 4, 7, 9, 2, _race["window"]["lamp"], false)
	_lights.glow(Vector2(x, -y), Vector2(20, 20), Color(_race["window"]["lamp"], 0.15))


func _brazier(pen: PuppetPen, x: float) -> void:
	_next(pen)
	_line(pen, Vector2(x, -2), Vector2(x, 16), 2.0, _race["door"]["frame"])
	_curve(pen, Vector2(x - 7, 20), Vector2(x, 14), Vector2(x + 7, 20), 3.5, 3.5, _race["trim"])
	_flame(x, 22, 1.0)


func _flame(x: float, y: float, size: float) -> void:
	var lamp: Color = _race["window"]["lamp"]
	var hot := lamp.lerp(Color("ff7a2e") if lamp.r > lamp.g else Color("2fd98a"), 0.75)
	for rim: float in [1.7, 0.0]:
		var color := PuppetPen.INK if rim > 0 else hot
		_curve(_lights, Vector2(x, y + 5 * size), Vector2(x - 3 * size, y + 12 * size), Vector2(x + 2 * size, y + 20 * size), 6 * size + rim, 0.6 + rim, color, false)
	_curve(_lights, Vector2(x, y + 3 * size), Vector2(x, y + 6 * size), Vector2(x, y + 11 * size), 3.4 * size, 0.5, lamp.lerp(Color.WHITE, 0.4), false)
	_lights.glow(Vector2(x, -y - 8 * size), Vector2(28, 28) * size, Color(lamp, 0.28))


# --- The sign of each people ----------------------------------------------------

## In a temple it is a window: it shines.
func _emblem(pen: PuppetPen, x: float, y: float, radius: float) -> void:
	var lit: bool = _kind.get("lit_emblem", false)
	var on := _lights if lit else pen
	_next(pen)
	_spot(pen, x, y, Vector2(radius, radius), _race["trim"], true, true)
	var field: Color = _race["window"]["lamp"] if lit else _race["wall"]["base"].darkened(0.25)
	_spot(on, x, y, Vector2(radius, radius) * 0.8, field)
	if lit:
		_lights.glow(Vector2(x, -y), Vector2(radius, radius) * 1.9, Color(_race["window"]["lamp"], 0.22))
	call("_emblem_" + String(_race["emblem"]), on, Vector2(x, y), radius, _race["wall"]["base"].darkened(0.45) if lit else _race["trim"].lightened(0.15), field)


func _emblem_rose(on: PuppetPen, at: Vector2, radius: float, _color: Color, _field: Color) -> void:
	for i in 6:
		var way := Vector2.from_angle(i * TAU / 6) * radius * 0.47
		_spot(on, at.x + way.x, at.y + way.y, Vector2(radius, radius) * 0.22, [Color("e8504a"), Color("4a7ee0")][i % 2])
	_spot(on, at.x, at.y, Vector2(radius, radius) * 0.2, Color("fff6e4"))


## A pick and a hammer, crossed.
func _emblem_rune(on: PuppetPen, at: Vector2, radius: float, color: Color, _field: Color) -> void:
	for side: float in [-1.0, 1.0]:
		_line(on, at + Vector2(side * 0.42, -0.46) * radius, at + Vector2(-side * 0.3, 0.34) * radius, radius * 0.07, color, false)
	_curve(on, at + Vector2(-0.62, 0.14) * radius, at + Vector2(-0.42, 0.56) * radius, at + Vector2(0.04, 0.56) * radius, radius * 0.06, radius * 0.06, color, false)
	_line(on, at + Vector2(0.14, 0.5) * radius, at + Vector2(0.48, 0.2) * radius, radius * 0.15, color, false)


func _emblem_moon(on: PuppetPen, at: Vector2, radius: float, color: Color, field: Color) -> void:
	_spot(on, at.x - radius * 0.06, at.y, Vector2(radius, radius) * 0.56, color)
	_spot(on, at.x + radius * 0.2, at.y + radius * 0.1, Vector2(radius, radius) * 0.46, field)
	_spot(on, at.x + radius * 0.26, at.y + radius * 0.12, Vector2(radius, radius) * 0.13, color)


## A lens inside a gear.
func _emblem_lens(on: PuppetPen, at: Vector2, radius: float, color: Color, _field: Color) -> void:
	for i in 4:
		var way := Vector2.from_angle(i * PI / 4) * radius * 0.62
		_line(on, at - way, at + way, radius * 0.1, color, false)
	_spot(on, at.x, at.y, Vector2(radius, radius) * 0.5, color)
	_spot(on, at.x, at.y, Vector2(radius, radius) * 0.36, Color("7fdcff"))
	_spot(on, at.x - radius * 0.12, at.y + radius * 0.12, Vector2(radius, radius) * 0.12, Color.WHITE)


## An open shackle with a link of its chain: they were slaves.
func _emblem_shackle(on: PuppetPen, at: Vector2, radius: float, color: Color, field: Color) -> void:
	_spot(on, at.x, at.y - radius * 0.46, Vector2(0.15, 0.24) * radius, color)
	_spot(on, at.x, at.y - radius * 0.5, Vector2(0.06, 0.12) * radius, field)
	_spot(on, at.x, at.y + radius * 0.14, Vector2(0.45, 0.43) * radius, color)
	_spot(on, at.x, at.y + radius * 0.16, Vector2(0.27, 0.25) * radius, field)
	_line(on, at + Vector2(0.1, 0.3) * radius, at + Vector2(0.26, 0.62) * radius, radius * 0.12, field, false)


func _emblem_spiral(on: PuppetPen, at: Vector2, radius: float, color: Color, _field: Color) -> void:
	for i in 5:
		var turns: Array[Vector2] = []
		for j in 3:
			var t := i + j * 0.5
			var far := 0.62 - t * 0.105
			turns.append(at + Vector2.from_angle(-t * PI * 0.55) * radius * (far * (1.32 if j == 1 else 1.0)))
		_curve(on, turns[0], turns[1], turns[2], radius * 0.09, radius * 0.09, color, false)


## A coin with a hole.
func _emblem_coin(on: PuppetPen, at: Vector2, radius: float, _color: Color, _field: Color) -> void:
	_spot(on, at.x, at.y, Vector2(radius, radius) * 0.62, Color("c9822a"))
	_spot(on, at.x, at.y + radius * 0.04, Vector2(radius, radius) * 0.52, Color("ffd34d"))
	_box(on, at.x, at.y - radius * 0.16, radius * 0.34, radius * 0.34, 1, Color("8a5224"), false)


func _emblem_bell(on: PuppetPen, at: Vector2, radius: float, color: Color, _field: Color) -> void:
	_curve(on, at + Vector2(0, 0.3) * radius, at, at + Vector2(0, -0.2) * radius, radius * 0.22, radius * 0.32, color, false)
	_line(on, at + Vector2(-0.38, -0.32) * radius, at + Vector2(0.38, -0.32) * radius, radius * 0.1, color, false)
	_spot(on, at.x, at.y - radius * 0.5, Vector2(radius, radius) * 0.12, color)


# --- What is made in each workshop -----------------------------------------------

func _craft_forge(pen: PuppetPen, x: float, y: float) -> void:
	_next(pen)
	_box(pen, x, y, 48, 32, 4, Color("948da3"))
	_box(pen, x, y + 28, 30, 30, 3, Color("7b7490"))
	_box(pen, x, y + 5, 30, 20, 8, DARK, false)
	_flame(x, y + 3, 0.95)


## A furnace like a small mountain.
func _craft_furnace(pen: PuppetPen, x: float, y: float) -> void:
	_next(pen)
	_curve(pen, Vector2(x, y + 24), Vector2(x, y + 38), Vector2(x, y + 54), 24, 12, Color("948da3"))
	_box(pen, x, y - 6, 54, 14, 3, Color("7b7490"))
	for tall: float in [38.0, 48.0]:
		_line(pen, Vector2(x - 12, y + tall), Vector2(x + 12, y + tall), 1.4, _race["trim"], false)
	_box(pen, x, y + 6, 24, 24, 11, DARK, false)
	_flame(x, y + 6, 0.95)


func _craft_loom(pen: PuppetPen, x: float, y: float) -> void:
	_next(pen)
	for side: float in [-1.0, 1.0]:
		_line(pen, Vector2(x + side * 23, y), Vector2(x + side * 23, y + 46), 2.4, Color("b98a58"))
	_line(pen, Vector2(x - 25, y + 44), Vector2(x + 25, y + 44), 2.6, Color("b98a58"))
	_line(pen, Vector2(x - 25, y + 8), Vector2(x + 25, y + 8), 2.6, Color("b98a58"))
	for i in 6:
		_line(_lights, Vector2(x + (i - 2.5) * 6.4, y + 11), Vector2(x + (i - 2.5) * 6.4, y + 41), 0.9, Color("fdf6e0"), false)
	_box(_lights, x, y + 11, 38, 16, 1, Color("5a8ff0"), false)
	_box(_lights, x, y + 17, 38, 4, 1, Color("ffe48c"), false)


func _bottle(pen: PuppetPen, x: float, y: float, size: float, color: Color) -> void:
	_line(pen, Vector2(x, y + 8 * size), Vector2(x, y + 15 * size), 2.4 * size, Color("dfeaf0"))
	_spot(pen, x, y + 6 * size, Vector2(7, 7) * size, color, true)
	_spot(_lights, x, y + 5.5 * size, Vector2(5.4, 5) * size, color.lightened(0.15))
	_spot(_lights, x - 2 * size, y + 8 * size, Vector2(1.7, 1.4) * size, Color.WHITE)
	_lights.glow(Vector2(x, -y - 6 * size), Vector2(20, 20) * size, Color(color, 0.28))


func _table(pen: PuppetPen, x: float, y: float) -> void:
	_next(pen)
	for side: float in [-1.0, 1.0]:
		_line(pen, Vector2(x + side * 21, y), Vector2(x + side * 21, y + 14), 2.4, Color("a5623a"))
	_box(pen, x, y + 13, 54, 7, 2, Color("c98a4e"))
	_next(pen)


func _craft_still(pen: PuppetPen, x: float, y: float) -> void:
	_table(pen, x, y)
	_curve(pen, Vector2(x - 13, y + 37), Vector2(x + 2, y + 52), Vector2(x + 13, y + 33), 1.8, 1.4, _race["trim"])
	_bottle(pen, x - 13, y + 20, 1.15, Color("63e08a"))
	_bottle(pen, x + 14, y + 20, 0.85, Color("5ac8ff"))


## A skin drying on a frame.
func _craft_hide(pen: PuppetPen, x: float, y: float) -> void:
	_next(pen)
	for side: float in [-1.0, 1.0]:
		_line(pen, Vector2(x + side * 24, y - 2), Vector2(x + side * 20, y + 48), 2.6, Color("a5623a"))
	for tall: float in [8.0, 44.0]:
		_line(pen, Vector2(x - 25, y + tall), Vector2(x + 25, y + tall), 2.2, Color("a5623a"))
	_next(pen)
	for side: float in [-1.0, 1.0]:
		_line(pen, Vector2(x - side * 15, y + 14), Vector2(x + side * 15, y + 39), 4.0, Color("eccb94"))
	_spot(pen, x, y + 26, Vector2(14, 14), Color("eccb94"), true, true)


func _craft_gadgets(pen: PuppetPen, x: float, y: float) -> void:
	_table(pen, x, y)
	for i in 4:
		var way := Vector2.from_angle(i * PI / 4) * 12
		_line(pen, Vector2(x - 11, y + 32) - way, Vector2(x - 11, y + 32) + way, 2.4, _race["trim"])
	_spot(pen, x - 11, y + 32, Vector2(9, 9), _race["trim"], true)
	_spot(pen, x - 11, y + 32, Vector2(3.5, 3.5), DARK)
	_bottle(pen, x + 14, y + 20, 0.95, Color("ff8a4a"))


func _craft_bottles(pen: PuppetPen, x: float, y: float) -> void:
	_table(pen, x, y)
	_bottle(pen, x - 15, y + 20, 0.9, Color("b86ae0"))
	_bottle(pen, x + 1, y + 20, 1.2, Color("63e08a"))
	_bottle(pen, x + 18, y + 20, 0.8, Color("b86ae0"))


func _anvil(pen: PuppetPen, x: float) -> void:
	var iron := Color("77718c")
	_next(pen)
	_box(pen, x, -7, 20, 9, 2, Color("a5623a"))
	_box(pen, x, 1, 10, 9, 1, iron)
	_curve(pen, Vector2(x + 7, 11), Vector2(x - 6, 12), Vector2(x - 19, 13), 4.6, 1.2, iron)
	_box(pen, x + 3, 7, 21, 9, 2, iron)
	_line(pen, Vector2(x - 6, 14), Vector2(x + 11, 14), 1.0, iron.lightened(0.4), false)


# --- What there is by the wall of each people --------------------------------------

func _barrel(pen: PuppetPen, x: float, y: float) -> void:
	_next(pen)
	_box(pen, x, y - 2, 18, 23, 6, Color("b87642"))
	for tall: float in [4.0, 15.0]:
		_line(pen, Vector2(x - 8, y + tall - 1), Vector2(x + 8, y + tall - 1), 1.3, Color("6d6681"), false)


func _yard_barrel(pen: PuppetPen, x: float) -> void:
	_barrel(pen, x, -2)


func _yard_flowers(pen: PuppetPen, x: float) -> void:
	_next(pen)
	for i in 3:
		_spot(pen, x + (i - 1) * 9, 4 + (i % 2) * 5, Vector2(8, 7), Color("5fb04a"), true)
	for place: Vector2 in [Vector2(-9, 6), Vector2(1, 11), Vector2(9, 5)]:
		_spot(pen, x + place.x, place.y, Vector2(2.6, 2.6), Color("ff7f9e"))


func _yard_ivy(pen: PuppetPen, x: float) -> void:
	_next(pen)
	for place: Vector3 in [Vector3(0, 5, 9), Vector3(-3, 17, 7), Vector3(1, 28, 6), Vector3(-2, 38, 4)]:
		_spot(pen, x + place.x, place.y, Vector2(place.z, place.z * 0.9), Color("4fb068"), true, true)
	for place: Vector2 in [Vector2(-3, 7), Vector2(-1, 25)]:
		_spot(pen, x + place.x, place.y, Vector2(2.4, 2.4), Color.WHITE)


func _yard_pipe(pen: PuppetPen, x: float) -> void:
	_next(pen)
	_line(pen, Vector2(x, 2), Vector2(x, 40), 3.6, _race["trim"])
	_curve(pen, Vector2(x, 40), Vector2(x, 50), Vector2(x - signf(x) * 10, 50), 3.6, 3.6, _race["trim"])
	for tall: float in [10.0, 34.0]:
		_box(pen, x, tall, 12, 5, 2, _race["accent"])


func _yard_spikes(pen: PuppetPen, x: float) -> void:
	_next(pen)
	for i in 3:
		_curve(pen, Vector2(x + (i - 1) * 9, -2), Vector2(x + (i - 1) * 10, 12), Vector2(x + (i - 1) * 12, 25 - absf(i - 1) * 4), 3.6, 0.7, Color("a9714a"))
	_line(pen, Vector2(x - 13, 8), Vector2(x + 13, 8), 1.8, Color("f7ead0"))


func _yard_menhir(pen: PuppetPen, x: float) -> void:
	_next(pen)
	_curve(pen, Vector2(x, 7), Vector2(x - 2, 20), Vector2(x + 1, 33), 11, 7, Color("a5a0b4"))
	_spot(pen, x - 3, 34, Vector2(3, 3.6), Color("cbc7d6"))
	_curve(pen, Vector2(x - 5, 19), Vector2(x, 26), Vector2(x + 5, 19), 1.1, 1.1, Color("6f6980"), false)
	_spot(pen, x - 6, 1, Vector2(7, 4.5), Color("5aa548"), true)


func _yard_crates(pen: PuppetPen, x: float) -> void:
	for crate: Vector3 in [Vector3(-3, -3, 20), Vector3(1, 17, 15)]:
		_next(pen)
		_box(pen, x + crate.x, crate.y, crate.z, crate.z, 2, Color("d99a54"))
		_line(pen, Vector2(x + crate.x - crate.z / 2 + 3, crate.y + 3), Vector2(x + crate.x + crate.z / 2 - 3, crate.y + crate.z - 3), 1.3, Color("a5623a"), false)


func _yard_weeds(pen: PuppetPen, x: float) -> void:
	_next(pen)
	for i in 4:
		var side := i - 1.5
		_curve(pen, Vector2(x + side * 4, -2), Vector2(x + side * 9, 12), Vector2(x + side * 5, 30 - absf(side) * 6), 2.8, 0.8, Color("4f9a6c"))
