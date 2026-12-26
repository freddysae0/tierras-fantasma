class_name GroundZoneView
extends Node2D
## One warned area on the ground (08, SMSG_GROUND_ZONE). During the warning it
## fills up; when it is full, it hits. A danger has a solid edge, diagonal
## stripes and "!"; a safe place, a dashed edge, no stripes and a tick: they
## are told apart without looking at the colour.

const TOKENS := {Opcodes.GroundStyle.GROUND_DANGER: "ground_danger", Opcodes.GroundStyle.GROUND_SAFE: "ground_safe",
	Opcodes.GroundStyle.GROUND_FIRE: "ground_fire", Opcodes.GroundStyle.GROUND_POISON: "ground_poison",
	Opcodes.GroundStyle.GROUND_WATER: "ground_water", Opcodes.GroundStyle.GROUND_SHADOW: "ground_shadow",
	Opcodes.GroundStyle.GROUND_HOLY: "ground_holy", Opcodes.GroundStyle.GROUND_INK: "ground_ink"}
## How long the hit of a zone without active time is seen.
const HIT_SECONDS := 0.3
const STRIPE_GAP := 12.0
const ARC_STEPS := 40
const DASH := 9.0

var fields := {}
var _elapsed := 0.0
var _outline: Array[PackedVector2Array] = []  # each a closed loop, in pixels
var _stripes := PackedVector2Array()
var _marks: Array[Vector2] = []  # where the sign goes


func setup(zone: Dictionary) -> void:
	fields = zone
	name = "GroundZone_%d" % zone["zone_id"]
	material = DayNight.unlit()  # a danger is as clear by night as by day
	position = Vector2(zone["x"], zone["y"]) * TerrainData.TILE_PIXELS
	_outline = loops(1.0)
	if not is_safe():
		_stripes = _make_stripes()
	_marks = _make_marks()


func is_safe() -> bool:
	return fields["style"] == Opcodes.GroundStyle.GROUND_SAFE


## 0 to 1: how much of the warning is over.
func progress() -> float:
	return 1.0 if fields["warn_ms"] <= 0 else clampf(_elapsed * 1000.0 / fields["warn_ms"], 0.0, 1.0)


## The warning is over: it is doing its damage.
func is_active() -> bool:
	return progress() >= 1.0


func is_over() -> bool:
	return _elapsed >= fields["warn_ms"] / 1000.0 + maxf(fields["active_ms"] / 1000.0, HIT_SECONDS)


func _process(delta: float) -> void:
	_elapsed += delta
	if is_over():
		queue_free()
	queue_redraw()


## The edge of the area when it is filled up to [param part], as closed loops
## around our position, in pixels. A ring has two: the outer one and the hole.
func loops(part: float) -> Array[PackedVector2Array]:
	var px := float(TerrainData.TILE_PIXELS)
	var a: float = fields["size_a"] * px
	var b: float = fields["size_b"] * px
	var angle: float = fields["angle"]
	var result: Array[PackedVector2Array] = []
	match fields["shape"]:
		Opcodes.GroundShape.GROUND_CIRCLE:
			result.append(_arc(a * part, 0.0, TAU))
		Opcodes.GroundShape.GROUND_RING:
			result.append(_arc(lerpf(b, a, part), 0.0, TAU))
			if b > 0.0:
				result.append(_arc(b, 0.0, TAU))
		Opcodes.GroundShape.GROUND_LINE:
			var way := Vector2.from_angle(angle) * a * part
			var side := Vector2.from_angle(angle).orthogonal() * b / 2.0
			result.append(PackedVector2Array([side, way + side, way - side, -side]))
		Opcodes.GroundShape.GROUND_CONE:
			var aperture: float = fields["size_b"]  # radians
			result.append(PackedVector2Array([Vector2.ZERO]) + _arc(a * part, angle - aperture / 2.0, angle + aperture / 2.0))
		Opcodes.GroundShape.GROUND_TILES:
			for t in fields["tiles"]:
				var centre := (Vector2(t["x"], t["y"]) + Vector2(0.5, 0.5)) * px - position
				var half := Vector2(px, px) / 2.0 * part
				result.append(PackedVector2Array([centre - half, centre + Vector2(half.x, -half.y), centre + half, centre + Vector2(-half.x, half.y)]))
	return result


static func _arc(radius: float, from: float, to: float) -> PackedVector2Array:
	var points := PackedVector2Array()
	var whole := is_equal_approx(to - from, TAU)
	for i in ARC_STEPS + (0 if whole else 1):
		points.append(Vector2.from_angle(lerpf(from, to, float(i) / ARC_STEPS)) * radius)
	return points


func _make_stripes() -> PackedVector2Array:
	var lines := PackedVector2Array()
	var ring: bool = fields["shape"] == Opcodes.GroundShape.GROUND_RING
	for i in _outline.size():
		if ring and i > 0:
			break  # the hole
		var box := Rect2(_outline[i][0], Vector2.ZERO)
		for p in _outline[i]:
			box = box.expand(p)
		var x := box.position.x - box.size.y
		while x < box.end.x:
			var stripe := PackedVector2Array([Vector2(x, box.end.y), Vector2(x + box.size.y, box.position.y)])
			for piece in Geometry2D.intersect_polyline_with_polygon(stripe, _outline[i]):
				var pieces: Array = Geometry2D.clip_polyline_with_polygon(piece, _outline[1]) if ring and _outline.size() > 1 else [piece]
				for p: PackedVector2Array in pieces:
					lines.append_array([p[0], p[p.size() - 1]])
			x += STRIPE_GAP
	return lines


func _make_marks() -> Array[Vector2]:
	var marks: Array[Vector2] = []
	var px := float(TerrainData.TILE_PIXELS)
	var way := Vector2.from_angle(fields["angle"])
	match fields["shape"]:
		Opcodes.GroundShape.GROUND_CIRCLE: marks.append(Vector2.ZERO)
		Opcodes.GroundShape.GROUND_RING:
			for i in 4:
				marks.append(Vector2.from_angle(i * TAU / 4.0) * (fields["size_a"] + fields["size_b"]) / 2.0 * px)
		Opcodes.GroundShape.GROUND_LINE: marks.append(way * fields["size_a"] / 2.0 * px)
		Opcodes.GroundShape.GROUND_CONE: marks.append(way * fields["size_a"] * 0.6 * px)
		Opcodes.GroundShape.GROUND_TILES:
			for t in fields["tiles"]:
				marks.append((Vector2(t["x"], t["y"]) + Vector2(0.5, 0.5)) * px - position)
	return marks


func _draw() -> void:
	var color := UiTheme.color(TOKENS.get(fields["style"], "ground_danger"))
	var dark := UiTheme.color("window")
	var active := is_active()
	var beat := 0.5 + 0.5 * sin(_elapsed * 12.0)
	_fill(1.0, Color(color, 0.12))
	_fill(progress(), Color(color, 0.32 + (0.2 * beat if active else 0.0)))
	if not _stripes.is_empty():
		draw_multiline(_stripes, Color(color, 0.75 if active else 0.45), 2.0)
	for loop in _outline:
		var closed := loop + PackedVector2Array([loop[0]])
		if is_safe():
			for i in closed.size() - 1:
				draw_dashed_line(closed[i], closed[i + 1], dark, 5.0, DASH)
				draw_dashed_line(closed[i], closed[i + 1], color, 3.0, DASH)
		else:
			draw_polyline(closed, dark, 4.0)
			draw_polyline(closed, color, 2.0)
	for at in _marks:
		if is_safe():
			var tick := PackedVector2Array([at + Vector2(-7, 0), at + Vector2(-2, 6), at + Vector2(8, -6)])
			draw_polyline(tick, dark, 6.0)
			draw_polyline(tick, color.lightened(0.4), 3.0)
		else:
			for part in [Rect2(at + Vector2(-1, -8), Vector2(3, 10)), Rect2(at + Vector2(-1, 5), Vector2(3, 3))]:
				draw_rect(part.grow(2), dark)
			for part in [Rect2(at + Vector2(-1, -8), Vector2(3, 10)), Rect2(at + Vector2(-1, 5), Vector2(3, 3))]:
				draw_rect(part, color.lightened(0.4))


func _fill(part: float, color: Color) -> void:
	if part <= 0.01:
		return
	if fields["shape"] == Opcodes.GroundShape.GROUND_RING:
		var px := float(TerrainData.TILE_PIXELS)
		var wide: float = (fields["size_a"] - fields["size_b"]) * px * part
		draw_arc(Vector2.ZERO, fields["size_b"] * px + wide / 2.0, 0.0, TAU, ARC_STEPS, color, wide)
		return
	for loop in loops(part):
		draw_colored_polygon(loop, color)
