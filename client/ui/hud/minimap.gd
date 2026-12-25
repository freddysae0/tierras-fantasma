class_name Minimap
extends Control
## Round minimap drawn from the chunks already loaded (17-mundo-zonas-y-viaje.md,
## R13): terrain colours around the player, entities as dots, north up.
## Redrawn a few times per second, not every frame, and the ground is a picture:
## painting it square by square stopped the game for a moment. A sea serpent is coiled
## around it, as in the corners of the old maps.

const TILES_RADIUS := 36.0
const REFRESH := 0.25
## One pixel of the ground every this many tiles is plenty at this size.
const GROUND_STEP := 2
## Its drawing is this wide where the map is this radius.
const SERPENT_SIZE := 300.0
const SERPENT_MAP := 104.0
## The mark of our body stays this far from the edge: room for its arrow.
const MARK_MARGIN := 14.0

var view: WorldView
var player_position := Vector2.ZERO
## Where our body lies while we are a spirit (tiles); INF if it is not in this map.
var corpse_position := Vector2.INF
## Quests and quest givers.
var marks: MapMarks
var _elapsed := 0.0
var _chunk_grounds := {}  # ChunkView -> Image, only of the loaded ones
var _ground: ImageTexture
var _circle: Image  # what shows of the ground
var _serpent := Ink.art("serpent")


func _init() -> void:
	texture_filter = CanvasItem.TEXTURE_FILTER_LINEAR_WITH_MIPMAPS


func _process(delta: float) -> void:
	_elapsed += delta
	if _elapsed >= REFRESH:
		_elapsed = 0.0
		queue_redraw()


func _draw() -> void:
	if view == null:
		return
	var radius := size.x / 2.0
	var center := Vector2(radius, radius)
	var scale := radius / TILES_RADIUS
	draw_circle(center + Vector2(0, 3), radius + 5, UiTheme.color("ink"), true, -1.0, true)
	draw_circle(center, radius, UiTheme.color("bar_back"))
	var ground := ground_image()
	if _ground == null:
		_ground = ImageTexture.create_from_image(ground)
	else:
		_ground.update(ground)
	draw_texture_rect(_ground, Rect2(center + (Vector2(_ground_origin()) - player_position) * scale, Vector2(ground.get_size()) * GROUND_STEP * scale), false)
	if marks != null:
		for goal in goals():
			MapMarks.draw_goal(self, goal["at_px"], goal["radius"] * scale, goal["turn_in"])
	for dot in dots():
		UnitDots.draw(self, dot["at"], dot)
	for giver in givers():
		MapMarks.draw_sign(self, giver["at"], giver["sign"], giver["color"])
	Ink.shape(self, PackedVector2Array([center + Vector2(0, -6), center + Vector2(4.5, 5), center + Vector2(0, 2.5), center + Vector2(-4.5, 5)]), Color.WHITE, 1.5)
	if _serpent != null:
		var wide := SERPENT_SIZE * radius / SERPENT_MAP
		draw_texture_rect(_serpent, Rect2(center - Vector2.ONE * wide / 2.0, Vector2.ONE * wide), false)
	Ink.text(self, get_theme_default_font(), Vector2(radius, 12), "N", UiTheme.size("font"), UiTheme.color("gold"))
	var way := goal_mark()
	if way["shown"]:
		MapMarks.draw_arrow(self, way["tip"], way["out"], UiTheme.color("gold"))
	_draw_corpse_mark(center)


## The goals of our quests that fit whole inside, with their place in pixels.
func goals() -> Array[Dictionary]:
	var inside: Array[Dictionary] = []
	if marks == null:
		return inside
	var radius := size.x / 2.0
	for goal in marks.goals():
		var away: Vector2 = (goal["at"] - player_position) * radius / TILES_RADIUS
		if away.length() + goal["radius"] * radius / TILES_RADIUS <= radius:
			goal["at_px"] = Vector2(radius, radius) + away
			inside.append(goal)
	return inside


## The quest givers with a sign that fit inside, with their place in pixels ("at").
func givers() -> Array[Dictionary]:
	var inside: Array[Dictionary] = []
	if marks == null:
		return inside
	var radius := size.x / 2.0
	for giver in marks.givers():
		var away: Vector2 = (giver["tiles"] - player_position) * radius / TILES_RADIUS
		if away.length() < radius - 6.0:
			giver["at"] = Vector2(radius, radius) + away
			inside.append(giver)
	return inside


## The way to the nearest goal when its area is not drawn whole inside: an
## arrow on the edge. Nothing if we are already in it.
func goal_mark() -> Dictionary:
	var goal := marks.nearest_goal(player_position) if marks != null else {}
	if goal.is_empty():
		return {"shown": false}
	var away: Vector2 = goal["at"] - player_position
	if away.length() <= goal["radius"] or away.length() + goal["radius"] <= TILES_RADIUS:
		return {"shown": false}
	var out := away.normalized()
	return {"shown": true, "quest_id": goal["quest_id"], "out": out, "tip": Vector2.ONE * size.x / 2.0 + out * (size.x / 2.0 + 4.0)}


## The units that fit inside, with the place of each one in pixels ("at").
func dots() -> Array[Dictionary]:
	var radius := size.x / 2.0
	var inside: Array[Dictionary] = []
	for dot in UnitDots.of(view):
		var away: Vector2 = (dot["tiles"] - player_position) * radius / TILES_RADIUS
		if away.length() < radius - UnitDots.PLAYER_RADIUS:
			dot["at"] = Vector2(radius, radius) + away
			inside.append(dot)
	return inside


## The mark of our body: {"shown", "at" (pixels), "outside": the body is
## beyond that point, so the mark stays there, in its direction}.
func corpse_mark() -> Dictionary:
	if corpse_position == Vector2.INF:
		return {"shown": false}
	var radius := size.x / 2.0
	var away := (corpse_position - player_position) * radius / TILES_RADIUS
	var outside := away.length() > radius - MARK_MARGIN
	return {"shown": true, "at": Vector2(radius, radius) + away.limit_length(radius - MARK_MARGIN), "outside": outside}


## A grave cross and, if the body is out of reach, an arrow towards it.
func _draw_corpse_mark(center: Vector2) -> void:
	var mark := corpse_mark()
	if not mark["shown"]:
		return
	var at: Vector2 = (mark["at"] as Vector2).round()
	var parts := [Rect2(at + Vector2(-1, -5), Vector2(3, 11)), Rect2(at + Vector2(-4, -2), Vector2(9, 3))]
	for part in parts:
		draw_rect(part.grow(1), UiTheme.color("window"))
	for part in parts:
		draw_rect(part, UiTheme.color("text"))
	if mark["outside"]:
		var out := (at - center).normalized()
		MapMarks.draw_arrow(self, center + out * (size.x / 2.0 + 4.0), out, UiTheme.color("text"))


## The tile of the first pixel of the ground: always even, so that a pixel shows
## the same tile wherever the player is.
func _ground_origin() -> Vector2i:
	return Vector2i(((player_position - Vector2.ONE * TILES_RADIUS) / GROUND_STEP).floor()) * GROUND_STEP


## The ground around the player, one pixel every GROUND_STEP tiles; clear where
## there is no chunk and out of the circle.
func ground_image() -> Image:
	var side := ceili(TILES_RADIUS * 2.0 / GROUND_STEP) + 1
	if _circle == null:
		_circle = Image.create_empty(side, side, false, Image.FORMAT_RGBA8)
		for y in side:
			for x in side:
				if Vector2(x + 0.5, y + 0.5).distance_to(Vector2.ONE * side / 2.0) <= side / 2.0:
					_circle.set_pixel(x, y, Color.WHITE)
	var image := Image.create_empty(side, side, false, Image.FORMAT_RGBA8)
	var origin := _ground_origin()
	var chunk_side := TerrainData.CHUNK_SIZE / GROUND_STEP
	var first := Vector2i((Vector2(origin) / TerrainData.CHUNK_SIZE).floor())
	var last := Vector2i((Vector2(origin + Vector2i.ONE * (side - 1) * GROUND_STEP) / TerrainData.CHUNK_SIZE).floor())
	for cy in range(first.y, last.y + 1):
		for cx in range(first.x, last.x + 1):
			var chunk: ChunkView = view.chunks.get("%d:%d" % [cx, cy])
			if chunk == null:
				continue
			var at := (Vector2i(cx, cy) * TerrainData.CHUNK_SIZE - origin) / GROUND_STEP
			var shown := Rect2i(Vector2i.ZERO, Vector2i.ONE * side).intersection(Rect2i(at, Vector2i.ONE * chunk_side))
			image.blit_rect_mask(_ground_of(chunk), _circle_for(at, chunk_side), Rect2i(shown.position - at, shown.size), shown.position)
	return image


## The circle as the mask of a chunk whose first pixel is at [param at].
func _circle_for(at: Vector2i, side: int) -> Image:
	var mask := Image.create_empty(side, side, false, Image.FORMAT_RGBA8)
	mask.blit_rect(_circle, Rect2i(at, Vector2i.ONE * side), Vector2i.ZERO)
	return mask


## The picture of a chunk, painted only the first time.
func _ground_of(chunk: ChunkView) -> Image:
	if _chunk_grounds.has(chunk):
		return _chunk_grounds[chunk]
	var loaded := view.chunks.values()
	for old in _chunk_grounds.keys():
		if not is_instance_valid(old) or old not in loaded:
			_chunk_grounds.erase(old)
	var side := TerrainData.CHUNK_SIZE / GROUND_STEP
	var image := Image.create_empty(side, side, false, Image.FORMAT_RGBA8)
	var colors := {}
	for y in side:
		for x in side:
			var id := TerrainData.corner(chunk.corners, x * GROUND_STEP, y * GROUND_STEP)
			if not colors.has(id):
				colors[id] = TerrainData.color(id)
			image.set_pixel(x, y, colors[id])
	_chunk_grounds[chunk] = image
	return image
