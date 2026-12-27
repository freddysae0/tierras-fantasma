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
##      does not flash with a blow) and whether it has a shade (in an eye, its lid)

enum Kind { LIMB, FLAT_LIMB, TRAIL, BALL, ELLIPSE, SPOT, GLOW, SLAB, EYE }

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
## How long something takes to go over the body or behind it, in seconds.
const SWAP_SECONDS := 0.12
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
## Seconds since the last pose. With INF nothing is on its way: it is as it is.
var elapsed := INF

## Where what is being drawn is moved to (see place()).
var _place := Transform3D.IDENTITY
var _placed := false
var _turn := 0.0  # how much of it is turning about the vertical axis
var _roll := 0.0  # and how much it leans on screen
var _cos := 1.0
var _sin := 0.0
var _groups: Array[Group] = []
var _group: Group
var _trunk: Group
var _last_trunk := -1
var _under := PackedVector4Array()
var _over := PackedVector4Array()
var _sides := {}  # name of a group -> Place


## Shapes that share one outline: what is inside has no lines between its parts.
class Group:
	var depth := 0.0
	var order := 0
	var steady := false
	var id := -1
	var lines := PackedVector4Array()
	var fills := PackedVector4Array()


## On which side of the body a group is, and where it was on each of them.
class Place:
	var over := 0.0  # 0 behind the body, 1 over it, or on its way
	var depth_behind := -0.01
	var depth_over := 0.01


func clear() -> void:
	place(Transform3D.IDENTITY)
	parts.clear()
	_groups.clear()
	_group = null
	_trunk = null
	_under.clear()
	_over.clear()


## Starts a group of shapes. [param at] decides what is in front of what, with
## [param bias] to have the last word. One that is [param steady] never
## slides from one side of the body to the other: it takes care of that itself.
func group(at: Vector3, bias: float = 0.0, steady := false) -> void:
	_group = Group.new()
	_group.depth = depth_of(at) + bias
	_group.order = _groups.size()
	_group.steady = steady
	_groups.append(_group)


## From now on everything is drawn moved by [param xf]: a head that nods or looks
## to one side is described as if it were straight.
func place(xf: Transform3D) -> void:
	_place = xf
	_placed = xf != Transform3D.IDENTITY
	_turn = atan2(xf.basis.z.x, xf.basis.z.z)
	var up := xf.basis.y
	_roll = atan2(up.x * _cos + up.z * _sin, up.y - (up.z * _cos - up.x * _sin) * TILT)


## How near us a point is once turned.
func depth_of(v: Vector3) -> float:
	if _placed:
		v = _place.basis * v
	return v.z * _cos - v.x * _sin


func project(v: Vector3) -> Vector2:
	if _placed:
		v = _place * v
	return Vector2(v.x * _cos + v.z * _sin, -v.y + (v.z * _cos - v.x * _sin) * TILT)


## The group that is open is the body: the others are behind it or over it.
## Without this, it is the one with the biggest shape.
func is_the_body() -> void:
	_trunk = _group


## 0 to 1 as something at [param from] turns towards us, between two depths. What
## is only on one side grows and narrows with it, instead of coming and going.
func shows(from: Vector3, nothing: float, all: float) -> float:
	return smoothstep(nothing, all, depth_of(from))


## The ellipse an ellipsoid looks like from here.
func flat_radii(radii: Vector3) -> Vector2:
	var wide := sqrt(pow(radii.x * _cos, 2) + pow(radii.z * _sin, 2))
	var deep := sqrt(pow(radii.x * _sin, 2) + pow(radii.z * _cos, 2))
	return Vector2(wide, sqrt(radii.y * radii.y + pow(deep * TILT, 2) * 0.5))


static func _packed(color: Color) -> float:
	return float(color.to_rgba32() >> 8)


func _add(kind: Kind, a: Vector4, b: Vector4, c: Vector3, color: Color, shaded: bool, outlined: bool) -> void:
	if _placed:
		match kind:
			Kind.LIMB, Kind.SLAB:
				a = _moved(a)
				b = _moved(b)
				c = _place * c
			Kind.BALL:
				a = _moved(a)
				b = Vector4(Vector2(b.x * cos(_turn), b.z * sin(_turn)).length(), b.y, Vector2(b.x * sin(_turn), b.z * cos(_turn)).length(), b.w)
				c.x = _roll
			Kind.FLAT_LIMB:  # its middle is already in its place
				var middle := Vector2(a.x + c.x, a.y + c.y) / 2.0
				var from := middle + (Vector2(a.x, a.y) - middle).rotated(_roll)
				var bend := middle + (Vector2(b.x, b.y) - middle).rotated(_roll)
				var to := middle + (Vector2(c.x, c.y) - middle).rotated(_roll)
				a = Vector4(from.x, from.y, 0, a.w)
				b = Vector4(bend.x, bend.y, 0, b.w)
				c = Vector3(to.x, to.y, 0)
			Kind.ELLIPSE:
				b.z += _roll
	if outlined:
		_group.lines.append(a)
		_group.lines.append(b)
		_group.lines.append(Vector4(c.x, c.y, c.z, INK_PACKED))
		_group.lines.append(Vector4(kind, line, -1.0, 0.0))
	_group.fills.append(a)
	_group.fills.append(b)
	_group.fills.append(Vector4(c.x, c.y, c.z, _packed(color)))
	_group.fills.append(Vector4(kind, 0.0, color.a, 1.0 if shaded else 0.0))


func _moved(v: Vector4) -> Vector4:
	var at := _place * Vector3(v.x, v.y, v.z)
	return Vector4(at.x, at.y, at.z, v.w)


## An ellipsoid. [param over]: from 0 to 1, how much of it has come out over
## the same one drawn behind (see _faded).
func ball(at: Vector3, radii: Vector3, color: Color, shaded := true, outlined := true, over := 1.0) -> void:
	_add(Kind.BALL, Vector4(at.x, at.y, at.z, 0.0), Vector4(radii.x, radii.y, radii.z, 0.0), Vector3.ZERO, color, shaded, outlined)
	if over < 1.0:
		if outlined:
			_group.lines[-1].z *= smoothstep(0.5, 1.0, over)
		_group.fills[-1].z *= smoothstep(0.0, 0.5, over)


## All there is in the group that is open has only come out so much, from 0 to
## 1, over the same shapes drawn behind.
func fade_group(over: float) -> void:
	if over < 1.0:
		_group.lines = _faded(_group.lines, over)
		_group.fills = _faded(_group.fills, over)


## Something stuck on the surface of a ball ([param from] its centre): it
## narrows towards the edge and disappears on the far side.
func on_surface(center: Vector3, from: Vector3, radii: Vector2, color: Color, turn := 0.0, outlined := false) -> void:
	if depth_of(from) < 0.12 * from.length():
		return
	if _placed:
		center = _place * center
		from = _place.basis * from
		turn += _roll
	var a := Vector4(center.x, center.y, center.z, radii.x)
	var b := Vector4(from.x, from.y, from.z, radii.y)
	if outlined:  # the outline of the group is under what it is stuck on: it needs its own
		_group.fills.append_array([a, b, Vector4(turn, 0, 0, INK_PACKED), Vector4(Kind.SPOT, 0.9, -1.0, 0.0)])
	_add(Kind.SPOT, a, b, Vector3(turn, 0, 0), color, false, false)


## An eye stuck on a ball like on_surface(), or something in it: a disc at
## [param at] and as big as [param big], both in eyes (1 is its edge). Nothing
## comes out of the eye nor over its upper lid (see packed_lid()).
func eye_piece(center: Vector3, from: Vector3, radii: Vector2, color: Color, at: Vector2, big: float, lid: float, grow := 0.0) -> void:
	if _placed:
		center = _place * center
		from = _place.basis * from
		var how := lid_of(lid)
		lid = packed_lid(how.x, how.y + sin(_roll))
	_group.fills.append_array([Vector4(center.x, center.y, center.z, radii.x), Vector4(from.x, from.y, from.z, radii.y),
			Vector4(at.x, at.y, big, _packed(color)), Vector4(Kind.EYE, grow, -1.0, lid)])


## Two numbers in one, because a piece has no room for more. [param height] of
## the upper lid: -1 the top of the eye, 1 its bottom. [param slant]: how much
## lower it is at the right edge than in the middle, from -1.5 to 1.5.
static func packed_lid(height: float, slant: float) -> float:
	return floorf((height + 2.0) * 1000.0 + 0.5) + clampf(slant / 4.0 + 0.5, 0.1, 0.9)


## The height and the slant of a packed lid.
static func lid_of(packed: float) -> Vector2:
	return Vector2(floorf(packed) / 1000.0 - 2.0, (packed - floorf(packed)) * 4.0 - 2.0)


## How wide an eye looks as its side turns away. [param front]: 1 facing us, 0
## in profile. The same as in the shader.
static func narrowed(front: float) -> float:
	return minf(1.0, front * 0.75 + 0.35) * smoothstep(0.12, 0.42, front)


## An ellipse already on screen.
func ellipse(at: Vector2, radii: Vector2, color: Color, turn := 0.0, shaded := false, outlined := false) -> void:
	_add(Kind.ELLIPSE, Vector4(at.x, at.y, 0, 0), Vector4(radii.x, radii.y, turn, 0), Vector3.ZERO, color, shaded, outlined)


## A rubber arm: a curve from a to c that bends towards b, with round ends.
func limb(a: Vector3, b: Vector3, c: Vector3, start: float, end: float, color: Color, shaded := true, outlined := true) -> void:
	_add(Kind.LIMB, Vector4(a.x, a.y, a.z, start), Vector4(b.x, b.y, b.z, end), c, color, shaded, outlined)


## The part of a limb that is nearer than [param plane], over what is already
## drawn whole behind the body. As the limb turns, the cut slides along it.
func limb_over(a: Vector3, b: Vector3, c: Vector3, start: float, end: float, color: Color, plane: float) -> void:
	var cut := _nearer(depth_of(a) - plane, depth_of(b) - plane, depth_of(c) - plane)
	if cut.y - cut.x < 0.001:
		return
	var from := a.lerp(b, cut.x).lerp(b.lerp(c, cut.x), cut.x)
	var to := a.lerp(b, cut.y).lerp(b.lerp(c, cut.y), cut.y)
	var bend := a.lerp(b, cut.x).lerp(b.lerp(c, cut.x), cut.y)
	var first := lerpf(start, end, cut.x)
	var last := lerpf(start, end, cut.y)
	limb(from, bend, to, first, last, color)
	# No line across the limb where it is cut: there the outline goes thin.
	var n := _group.lines.size() - NUMBERS
	_group.lines[n].w -= line * smoothstep(0.0, 0.25, cut.x)
	_group.lines[n + 1].w -= line * smoothstep(0.0, 0.25, 1.0 - cut.y)


## How much of a limb is nearer than [param plane]: 0 nothing, 1 all of it, and
## in between when it goes through it.
func nearer(a: Vector3, b: Vector3, c: Vector3, plane: float) -> float:
	var cut := _nearer(depth_of(a) - plane, depth_of(b) - plane, depth_of(c) - plane)
	return cut.y - cut.x


## From where to where along a curve its depth is over 0, given at its three points.
static func _nearer(a: float, b: float, c: float) -> Vector2:
	var bow := a - 2.0 * b + c
	if a > 0.0 and c > 0.0:
		return Vector2(0, 1)
	if a <= 0.0 and b <= 0.0 and c <= 0.0:
		return Vector2.ZERO
	var roots: Array[float] = []
	if absf(bow) < 0.0001:
		if absf(a - c) > 0.0001:
			roots.append(a / (a - c))
	else:
		var inside := b * b - a * c
		if inside > 0.0:
			roots.append((a - b - sqrt(inside)) / bow)
			roots.append((a - b + sqrt(inside)) / bow)
			roots.sort()
	roots = roots.filter(func(t: float) -> bool: return t > 0.0 and t < 1.0)
	if roots.is_empty():
		return Vector2.ZERO
	return Vector2(0.0 if a > 0.0 else roots[0], 1.0 if c > 0.0 else roots[-1])


func flat_limb(a: Vector2, b: Vector2, c: Vector2, start: float, end: float, color: Color, shaded := false, outlined := true) -> void:
	_add(Kind.FLAT_LIMB, Vector4(a.x, a.y, 0, start), Vector4(b.x, b.y, 0, end), Vector3(c.x, c.y, 0), color, shaded, outlined)


## The same with its three points projected one by one: they already lean with
## what is being drawn (see place()).
func stroke(a: Vector2, b: Vector2, c: Vector2, start: float, end: float, color: Color) -> void:
	var was := _placed
	_placed = false
	flat_limb(a, b, c, start, end, color, false, false)
	_placed = was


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


## The same light, but of the group that is open, under what comes after in it:
## what is in front of the group hides it.
func halo(at: Vector2, radii: Vector2, color: Color) -> void:
	_group.lines.append_array([Vector4(at.x, at.y, 0, 0.12), Vector4(radii.x, radii.y, 0, 0),
			Vector4(0, 0, 0, _packed(color)), Vector4(Kind.GLOW, 0.0, color.a, 0.0)])


## The contact shadow: the ground gets little light where something stands. It
## stays on the ground, whatever the body does.
func contact(at: Vector2, radii: Vector2, strength := 0.42) -> void:
	_under.append_array([Vector4(at.x, at.y, 0, 0.3), Vector4(radii.x, radii.y, 0, 0),
			Vector4(0, 0, 0, INK_PACKED), Vector4(Kind.GLOW, 0.0, strength, 1.0)])


## Puts all the groups in [member parts], from the farthest to the nearest.
## [param xf]: what happens to the whole body.
func finish(xf := Transform2D.IDENTITY) -> void:
	_slide_past_the_body()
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


## What goes from behind the body to the front, or back, does not jump: it stays
## whole behind while it comes out, or fades, over the body.
func _slide_past_the_body() -> void:
	var alike := {}
	for g in _groups:
		if g.fills.is_empty():
			continue
		# Some groups are not there in every pose, so their order does not name
		# them: their colour does, and which one of that colour it is.
		g.id = int(g.fills[2].w) * MAX_PARTS
		while alike.has(g.id):
			g.id += 1
		alike[g.id] = true
	var trunk := _trunk if _trunk != null else _biggest()
	if trunk == null:
		return
	_last_trunk = trunk.id
	for i in _groups.size():
		var g := _groups[i]
		if g == trunk or g.steady or g.fills.is_empty():
			continue
		var depth := g.depth - trunk.depth
		var is_over := depth > 0.0 or (depth == 0.0 and g.order > trunk.order)
		var side: Place = _sides.get(g.id)
		if side == null:
			side = Place.new()
			side.over = 1.0 if is_over else 0.0
			_sides[g.id] = side
		if is_over:
			side.depth_over = maxf(depth, 0.01)
		else:
			side.depth_behind = minf(depth, -0.01)
		var goal := 1.0 if is_over else 0.0
		if side.over == goal:
			continue
		side.over = move_toward(side.over, goal, absf(elapsed) / SWAP_SECONDS)
		if side.over == goal or _written() + g.lines.size() + g.fills.size() > MAX_PARTS * NUMBERS:
			continue
		var copy := Group.new()
		copy.order = g.order
		copy.depth = trunk.depth + side.depth_over
		copy.lines = _faded(g.lines, side.over)
		copy.fills = _faded(g.fills, side.over)
		g.depth = trunk.depth + side.depth_behind
		_groups.append(copy)


## How many numbers all the groups have now.
func _written() -> int:
	var total := _under.size() + _over.size()
	for g in _groups:
		total += g.lines.size() + g.fills.size()
	return total


## The group with the biggest shape; the same as in the last pose if it is there.
func _biggest() -> Group:
	var found: Group = null
	var most := 0.0
	for g in _groups:
		if g.fills.is_empty():
			continue
		if g.id == _last_trunk:
			return g
		var bulk := _bulk(g)
		if bulk > most:
			most = bulk
			found = g
	return found


static func _bulk(g: Group) -> float:
	var most := 0.0
	for i in range(0, g.fills.size(), NUMBERS):
		var a := g.fills[i]
		var b := g.fills[i + 1]
		match int(g.fills[i + 3].x):
			Kind.BALL: most = maxf(most, b.y * maxf(b.x, b.z))
			Kind.LIMB: most = maxf(most, maxf(a.w, b.w) * (maxf(a.w, b.w) + Vector3(a.x, a.y, a.z).distance_to(Vector3(b.x, b.y, b.z))))
	return most


## The same pieces, less opaque. First come the fills, which change nothing where
## the same shape already shows, and once they hide what is under them, the
## outlines: so there is never a line inside the shape.
static func _faded(pieces: PackedVector4Array, over: float) -> PackedVector4Array:
	var out := pieces.duplicate()
	for i in range(3, out.size(), NUMBERS):
		out[i].z *= smoothstep(0.0, 0.5, over) if out[i].y == 0.0 else smoothstep(0.5, 1.0, over)
	return out


## Forgets where everything was: the next pose has nothing on its way.
func forget() -> void:
	_sides.clear()
	_last_trunk = -1


## Whether something is still going from one side of the body to the other.
func is_sliding() -> bool:
	return _sides.values().any(func(side: Place) -> bool: return side.over > 0.0 and side.over < 1.0)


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
