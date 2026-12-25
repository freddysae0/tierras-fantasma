class_name PuppetPen
extends RefCounted
## Draws cartoon shapes: a thick dark outline, flat colour and one hard shade.
##
## A puppet is described in three dimensions (x to its left hand side on screen
## when it faces us, y up, z forward; pixels of the world, the origin between
## its feet). It is turned by [member yaw] and flattened the way the tilted
## camera sees it, so one description works for every direction.
##
## The pen only writes a list of pieces; puppet.gdshader turns each one into its
## shape in the graphics card. A piece is four Vector4:
##   0  where it starts, and its thickness there
##   1  where it bends (or its radii), and its thickness at the end
##   2  where it ends, and its colour in one number
##   3  its kind, how much bigger it is (the outline), its opacity (negative: it
##      does not flash with a blow) and whether it has a shade

enum Kind { LIMB, FLAT_LIMB, TRAIL, BALL, ELLIPSE, SPOT, GLOW, SLAB }

const SHADER := preload("res://cartoon/puppet.gdshader")
const RING := 24
const HALF := RING / 2
const MAX_PARTS := 160
const NUMBERS := 4  # Vector4 per piece
## The mesh comes in several sizes, so as not to send points that nobody uses.
const MESH_STEP := 32
## How much of what is in front or behind shows as lower or higher on screen.
const TILT := 0.5
const OUTLINE := 1.7
const FADE := 0.32  # half the width of the smooth edge
const INK := Color("2a1c36")
const INK_PACKED := float(0x2a1c36)

static var _meshes := {}

var yaw := 0.0:
	set(value):
		yaw = value
		_cos = cos(value)
		_sin = sin(value)
## Mixed into every colour, by its alpha: the flash of a blow.
var tint := Color(1, 1, 1, 0)
## Thickness of the outline and of the smooth edge, in pixels of the puppet:
## one that is drawn bigger needs less to look the same.
var line := OUTLINE
var fade := FADE
## The whole list, once finished, and what happens to the body as a whole.
var parts := PackedVector4Array()
var body := Transform2D.IDENTITY

var _cos := 1.0
var _sin := 0.0
var _groups: Array[Group] = []
var _group: Group
var _under := PackedVector4Array()
var _over := PackedVector4Array()


## Shapes that share one outline: what is inside has no lines between its parts.
class Group:
	var depth := 0.0
	var order := 0
	var lines := PackedVector4Array()
	var fills := PackedVector4Array()


func clear() -> void:
	parts.clear()
	_groups.clear()
	_group = null
	_under.clear()
	_over.clear()


## Starts a group of shapes. [param at] decides what is in front of what, with
## [param bias] to have the last word.
func group(at: Vector3, bias: float = 0.0) -> void:
	_group = Group.new()
	_group.depth = depth_of(at) + bias
	_group.order = _groups.size()
	_groups.append(_group)


## How near us a point is once turned.
func depth_of(v: Vector3) -> float:
	return v.z * _cos - v.x * _sin


func project(v: Vector3) -> Vector2:
	return Vector2(v.x * _cos + v.z * _sin, -v.y + depth_of(v) * TILT)


## The ellipse an ellipsoid looks like from here.
func flat_radii(radii: Vector3) -> Vector2:
	var wide := sqrt(pow(radii.x * _cos, 2) + pow(radii.z * _sin, 2))
	var deep := sqrt(pow(radii.x * _sin, 2) + pow(radii.z * _cos, 2))
	return Vector2(wide, sqrt(radii.y * radii.y + pow(deep * TILT, 2) * 0.5))


static func _packed(color: Color) -> float:
	return float(color.to_rgba32() >> 8)


func _add(kind: Kind, a: Vector4, b: Vector4, c: Vector3, color: Color, shaded: bool, outlined: bool) -> void:
	if outlined:
		_group.lines.append(a)
		_group.lines.append(b)
		_group.lines.append(Vector4(c.x, c.y, c.z, INK_PACKED))
		_group.lines.append(Vector4(kind, line, -1.0, 0.0))
	_group.fills.append(a)
	_group.fills.append(b)
	_group.fills.append(Vector4(c.x, c.y, c.z, _packed(color)))
	_group.fills.append(Vector4(kind, 0.0, color.a, 1.0 if shaded else 0.0))


## An ellipsoid.
func ball(at: Vector3, radii: Vector3, color: Color, shaded := true, outlined := true) -> void:
	_add(Kind.BALL, Vector4(at.x, at.y, at.z, 0.0), Vector4(radii.x, radii.y, radii.z, 0.0), Vector3.ZERO, color, shaded, outlined)


## Something stuck on the surface of a ball ([param from] its centre): it
## narrows towards the edge and disappears on the far side.
func on_surface(center: Vector3, from: Vector3, radii: Vector2, color: Color, turn := 0.0, outlined := false) -> void:
	if depth_of(from) < 0.12 * from.length():
		return
	var a := Vector4(center.x, center.y, center.z, radii.x)
	var b := Vector4(from.x, from.y, from.z, radii.y)
	if outlined:  # the outline of the group is under what it is stuck on: it needs its own
		_group.fills.append_array([a, b, Vector4(turn, 0, 0, INK_PACKED), Vector4(Kind.SPOT, 0.9, -1.0, 0.0)])
	_add(Kind.SPOT, a, b, Vector3(turn, 0, 0), color, false, false)


## An ellipse already on screen.
func ellipse(at: Vector2, radii: Vector2, color: Color, turn := 0.0, shaded := false, outlined := false) -> void:
	_add(Kind.ELLIPSE, Vector4(at.x, at.y, 0, 0), Vector4(radii.x, radii.y, turn, 0), Vector3.ZERO, color, shaded, outlined)


## A rubber arm: a curve from a to c that bends towards b, with round ends.
func limb(a: Vector3, b: Vector3, c: Vector3, start: float, end: float, color: Color, shaded := true, outlined := true) -> void:
	_add(Kind.LIMB, Vector4(a.x, a.y, a.z, start), Vector4(b.x, b.y, b.z, end), c, color, shaded, outlined)


func flat_limb(a: Vector2, b: Vector2, c: Vector2, start: float, end: float, color: Color, shaded := false, outlined := true) -> void:
	_add(Kind.FLAT_LIMB, Vector4(a.x, a.y, 0, start), Vector4(b.x, b.y, 0, end), Vector3(c.x, c.y, 0), color, shaded, outlined)


## A flat board with the corners a, b, c and the one that is missing, rounded.
func slab(a: Vector3, b: Vector3, c: Vector3, corner: float, color: Color, outlined := true) -> void:
	_add(Kind.SLAB, Vector4(a.x, a.y, a.z, corner), Vector4(b.x, b.y, b.z, 0), c, color, false, outlined)


## The trail of a blow: from where the weapon was to where it is, wider and
## clearer. It has no outline and casts no shadow.
func trail(from: Vector2, bend: Vector2, to: Vector2, start: float, end: float, color: Color) -> void:
	_group.fills.append_array([Vector4(from.x, from.y, 0, start), Vector4(bend.x, bend.y, 0, end),
			Vector4(to.x, to.y, 0, _packed(color)), Vector4(Kind.TRAIL, 0.0, color.a, 0.0)])


## A soft spot that fades to nothing at its edge, over everything (magic).
func glow(at: Vector2, radii: Vector2, color: Color) -> void:
	_over.append_array([Vector4(at.x, at.y, 0, 0.12), Vector4(radii.x, radii.y, 0, 0),
			Vector4(0, 0, 0, _packed(color)), Vector4(Kind.GLOW, 0.0, color.a, 0.0)])


## The contact shadow: the ground gets little light where something stands. It
## stays on the ground, whatever the body does.
func contact(at: Vector2, radii: Vector2, strength := 0.42) -> void:
	_under.append_array([Vector4(at.x, at.y, 0, 0.3), Vector4(radii.x, radii.y, 0, 0),
			Vector4(0, 0, 0, INK_PACKED), Vector4(Kind.GLOW, 0.0, strength, 1.0)])


## Puts all the groups in [member parts], from the farthest to the nearest.
## [param xf]: what happens to the whole body.
func finish(xf := Transform2D.IDENTITY) -> void:
	_groups.sort_custom(func(a: Group, b: Group) -> bool:
		return a.depth < b.depth if a.depth != b.depth else a.order < b.order)
	body = xf
	for i in range(0, _under.size(), NUMBERS):  # it is out of the body, but not of its size
		_under[i] = Vector4(_under[i].x + xf.origin.x, _under[i].y, 0, _under[i].w)
		_under[i + 1] *= xf.get_scale().x
	parts.append_array(_under)
	for g in _groups:
		parts.append_array(g.lines)
		parts.append_array(g.fills)
	parts.append_array(_over)
	assert(part_count() <= MAX_PARTS, "a puppet with too many pieces")


func part_count() -> int:
	return parts.size() / NUMBERS


## Gives what is finished to the material that draws it.
func show_on(material: ShaderMaterial) -> void:
	material.set_shader_parameter("parts", parts)
	material.set_shader_parameter("part_count", part_count())
	material.set_shader_parameter("yaw", yaw)
	material.set_shader_parameter("fade", fade)
	material.set_shader_parameter("tint", tint)
	material.set_shader_parameter("body_x", body.x)
	material.set_shader_parameter("body_y", body.y)
	material.set_shader_parameter("body_at", body.origin)


## The mesh that holds at least [param count] pieces.
static func mesh_for(count: int) -> ArrayMesh:
	var room := mini(ceili(count / float(MESH_STEP)) * MESH_STEP, MAX_PARTS)
	if not _meshes.has(room):
		_meshes[room] = _make_mesh(room)
	return _meshes[room]


static func _make_mesh(room: int) -> ArrayMesh:
	var places := PackedVector2Array()
	var edges := PackedVector2Array()
	var indices := PackedInt32Array()
	for part in room:
		var first := places.size()
		for edge in 2:
			for i in RING:
				places.append(Vector2(part, i))
				edges.append(Vector2(edge, 0))
		for i in HALF - 1:
			var j := RING - 1 - i
			for index: int in [i, i + 1, j, i + 1, j - 1, j]:
				indices.append(first + index)
		for i in RING:
			var j := (i + 1) % RING
			for index: int in [i, j, RING + i, j, RING + j, RING + i]:
				indices.append(first + index)
	var arrays := []
	arrays.resize(Mesh.ARRAY_MAX)
	arrays[Mesh.ARRAY_VERTEX] = places
	arrays[Mesh.ARRAY_TEX_UV] = edges
	arrays[Mesh.ARRAY_INDEX] = indices
	var mesh := ArrayMesh.new()
	mesh.add_surface_from_arrays(Mesh.PRIMITIVE_TRIANGLES, arrays, [], {}, Mesh.ARRAY_FLAG_USE_2D_VERTICES)
	return mesh
