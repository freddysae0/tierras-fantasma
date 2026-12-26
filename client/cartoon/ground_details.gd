class_name GroundDetails
extends RefCounted
## Blades of grass, flowers, pebbles, shells, cracks…: the small things lying on
## the ground of some rows of a chunk. All of them are made of ovals, in a
## single mesh that is drawn at once (ground_detail.gdshader).

const EDGE := 1.2  # the squares are a bit bigger than their oval, for its smooth edge
const PETALS := ["ffffff", "ffd84d", "ff8fb3", "a9c4ff"]
const SHELLS := ["ffb8a0", "fff1dc", "f7a8bd"]
const PEBBLE := Color("a8a3b3")

var _points := PackedVector2Array()
var _uvs := PackedVector2Array()
var _colors := PackedColorArray()
var _indices := PackedInt32Array()


## Adds one thing. [param what]: a key of "details" in terrain_cartoon.json;
## [param look]: that of its terrain (CartoonGround.look).
func add(what: String, at: Vector2, look: Dictionary, rng: RandomNumberGenerator) -> void:
	match what:
		"tuft": _tuft(at, look, rng)
		"flower": _flower(at, look, rng)
		"pebble": _pebble(at, look, rng)
		"shell": _shell(at, rng)
		"crack": _crack(at, look, rng)
		"ripple": _ripple(at, look, rng)
		"spark": _spark(at, look, rng)


func is_empty() -> bool:
	return _points.is_empty()


## Only from the main thread.
func mesh() -> ArrayMesh:
	var arrays := []
	arrays.resize(Mesh.ARRAY_MAX)
	arrays[Mesh.ARRAY_VERTEX] = _points
	arrays[Mesh.ARRAY_TEX_UV] = _uvs
	arrays[Mesh.ARRAY_COLOR] = _colors
	arrays[Mesh.ARRAY_INDEX] = _indices
	var made := ArrayMesh.new()
	made.add_surface_from_arrays(Mesh.PRIMITIVE_TRIANGLES, arrays, [], {}, Mesh.ARRAY_FLAG_USE_2D_VERTICES)
	return made


func _oval(at: Vector2, radii: Vector2, color: Color, turn := 0.0) -> void:
	var first := _points.size()
	var x := Vector2.from_angle(turn) * radii.x * EDGE
	var y := Vector2.from_angle(turn + PI / 2) * radii.y * EDGE
	_points.append_array([at - x - y, at + x - y, at + x + y, at - x + y])
	_uvs.append_array([Vector2(-EDGE, -EDGE), Vector2(EDGE, -EDGE), Vector2(EDGE, EDGE), Vector2(-EDGE, EDGE)])
	for i in 4:
		_colors.append(color)
	_indices.append_array([first, first + 1, first + 2, first, first + 2, first + 3])


## A long oval from a point to another.
func _blade(from: Vector2, to: Vector2, width: float, color: Color) -> void:
	_oval((from + to) / 2.0, Vector2(from.distance_to(to) / 2.0, width), color, (to - from).angle())


## Something that stands: as tall as it looks, not flattened with the ground.
static func _up(height: float) -> float:
	return -height * WorldTilt.UPRIGHT.y


func _tuft(at: Vector2, look: Dictionary, rng: RandomNumberGenerator) -> void:
	var edge: Color = look["edge"]
	var color: Color = edge.lerp(look["color"], 0.35)
	var tall := rng.randf_range(5.0, 8.5)
	_oval(at + Vector2(0, 0.5), Vector2(4.5, 1.4), Color(edge, 0.35))
	for i in 3:
		var side := (i - 1) * rng.randf_range(2.6, 4.2)
		var tip := at + Vector2(side * 1.35, _up(tall * (1.0 if i == 1 else 0.68)))
		_blade(at + Vector2(side * 0.35, 1.0), tip, 1.15, color)


func _flower(at: Vector2, look: Dictionary, rng: RandomNumberGenerator) -> void:
	var petals := Color(PETALS[rng.randi() % PETALS.size()])
	var heart := Color("ffc531") if petals != Color("ffd84d") else Color("f08a2c")
	for n in rng.randi_range(1, 3):
		var foot := at + Vector2(n * 7.0 - 7.0, rng.randf_range(-3.0, 3.0))
		var head := foot + Vector2(rng.randf_range(-1.0, 1.0), _up(rng.randf_range(4.0, 6.0)))
		_blade(foot, head, 0.7, look["edge"])
		_oval(head, Vector2(3.4, 3.4 * WorldTilt.UPRIGHT.y), look["edge"])
		for i in 5:
			var way := Vector2.from_angle(i * TAU / 5.0 - PI / 2) * 1.75
			_oval(head + Vector2(way.x, way.y * WorldTilt.UPRIGHT.y), Vector2(1.35, 1.5), petals)
		_oval(head, Vector2(1.05, 1.3), heart)


func _pebble(at: Vector2, look: Dictionary, rng: RandomNumberGenerator) -> void:
	var color := PEBBLE.lerp(look["color"], 0.35)
	for n in rng.randi_range(1, 3):
		var place := at + Vector2(n * 6.5 - 6.5, rng.randf_range(-2.5, 2.5))
		var radii := Vector2(rng.randf_range(2.0, 3.8), 0.0)
		radii.y = radii.x * rng.randf_range(0.75, 0.95)
		_oval(place + Vector2(1.8, 1.4), radii + Vector2(1.4, 0.4), Color(PuppetPen.INK, 0.2))
		_oval(place, radii + Vector2(1.0, 1.0), look["edge"].lerp(PuppetPen.INK, 0.5))
		_oval(place, radii, color.darkened(0.16))
		_oval(place + Vector2(-0.35, -0.55), radii * 0.8, color.lightened(0.12))


func _shell(at: Vector2, rng: RandomNumberGenerator) -> void:
	var color := Color(SHELLS[rng.randi() % SHELLS.size()])
	var turn := rng.randf_range(-0.7, 0.7)
	_oval(at, Vector2(4.3, 4.0), color.lerp(PuppetPen.INK, 0.6), turn)
	_oval(at, Vector2(3.4, 3.1), color, turn)
	for i in 3:
		var way := Vector2.from_angle(turn - PI / 2 + (i - 1) * 0.6)
		_blade(at + way * 0.6 + Vector2(0, 1.6), at + way * 2.6, 0.32, color.lerp(PuppetPen.INK, 0.35))


func _crack(at: Vector2, look: Dictionary, rng: RandomNumberGenerator) -> void:
	var glows: bool = look["kind"] == CartoonGround.Kind.SPIRIT
	var way := rng.randf() * TAU
	var points := [at]
	for i in 4:
		way += rng.randf_range(0.45, 0.95) * (1.0 if i % 2 == 0 else -1.0)
		points.append(points[i] + Vector2.from_angle(way) * rng.randf_range(4.0, 7.5))
	for i in 4:
		var width := (1.7 - i * 0.3) * (1.3 if glows else 0.75)
		_blade(points[i], points[i + 1], width, look["edge"])
	if glows:
		for i in 3:
			_blade(points[i], points[i + 1], 0.75 - i * 0.12, look["spot"].lightened(0.35))


func _ripple(at: Vector2, look: Dictionary, rng: RandomNumberGenerator) -> void:
	var color: Color = look["color"].lerp(look["edge"], 0.45)
	var wide := rng.randf_range(3.5, 6.5)
	for i in rng.randi_range(1, 2):
		var place := at + Vector2(i * 5.0, i * 4.5)
		_blade(place + Vector2(-wide * 1.5, 1.3), place + Vector2(-wide * 0.1, -0.2), 0.75, color)
		_blade(place + Vector2(-wide * 0.45, -0.1), place + Vector2(wide * 0.9, 1.1), 0.75, color)


func _spark(at: Vector2, look: Dictionary, rng: RandomNumberGenerator) -> void:
	var color: Color = look["spot"].lightened(0.3)
	var radius := rng.randf_range(1.2, 2.2)
	_oval(at, Vector2(radius, radius) * 2.8, Color(color, 0.22))
	_oval(at, Vector2(radius * 0.55, radius * 1.7), color)
	_oval(at, Vector2(radius * 1.35, radius * 0.6), color)
