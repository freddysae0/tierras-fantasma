class_name Minimap
extends Control
## Round minimap drawn from the chunks already loaded (17-mundo-zonas-y-viaje.md,
## R13): terrain colours around the player, entities as dots, north up.
## Redrawn a few times per second, not every frame.

const TILES_RADIUS := 36.0
const REFRESH := 0.25
## The mark of our body stays this far from the edge: room for its arrow.
const MARK_MARGIN := 14.0

var view: WorldView
var player_position := Vector2.ZERO
## Where our body lies while we are a spirit (tiles); INF if it is not in this map.
var corpse_position := Vector2.INF
var _elapsed := 0.0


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
	draw_circle(center, radius + 2, UiTheme.color("minimap_ring"))
	draw_circle(center, radius, Color.BLACK)
	var step := 2  # one dot every 2 tiles is plenty at this size
	for dy in range(-int(TILES_RADIUS), int(TILES_RADIUS) + 1, step):
		for dx in range(-int(TILES_RADIUS), int(TILES_RADIUS) + 1, step):
			if dx * dx + dy * dy > TILES_RADIUS * TILES_RADIUS:
				continue
			var t := _terrain_at(floori(player_position.x) + dx, floori(player_position.y) + dy)
			if t >= 0:
				draw_rect(Rect2(center + Vector2(dx, dy) * scale, Vector2.ONE * step * scale), TerrainData.color(t))
	for dot in dots():
		UnitDots.draw(self, dot["at"], dot)
	draw_circle(center, 2.5, Color.WHITE)
	draw_string(get_theme_default_font(), Vector2(radius - 3, 11), "N", HORIZONTAL_ALIGNMENT_LEFT, -1, UiTheme.size("font"), UiTheme.color("gold"))
	_draw_corpse_mark(center)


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
		var side := out.orthogonal() * 5.0
		var tip := center + out * (size.x / 2.0 + 4.0)
		var arrow := PackedVector2Array([tip, tip - out * 7.0 + side, tip - out * 7.0 - side])
		draw_polyline(arrow + PackedVector2Array([arrow[0], arrow[1]]), UiTheme.color("window"), 3.0)
		draw_colored_polygon(arrow, UiTheme.color("text"))


func _terrain_at(tx: int, ty: int) -> int:
	var size_c := TerrainData.CHUNK_SIZE
	var cx := floori(float(tx) / size_c)
	var cy := floori(float(ty) / size_c)
	var chunk: ChunkView = view.chunks.get("%d:%d" % [cx, cy])
	if chunk == null:
		return -1
	return TerrainData.corner(chunk.corners, tx - cx * size_c, ty - cy * size_c)
