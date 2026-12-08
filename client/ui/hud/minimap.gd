class_name Minimap
extends Control
## Round minimap drawn from the chunks already loaded (17-mundo-zonas-y-viaje.md,
## R13): terrain colours around the player, entities as dots, north up.
## Redrawn a few times per second, not every frame.

const TILES_RADIUS := 36.0
const REFRESH := 0.25

var view: WorldView
var player_position := Vector2.ZERO
var my_guid := 0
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
	for guid in view.views:
		var e: EntityView = view.views[guid]
		var rel := (e.tile_position() - player_position) * scale
		if rel.length() < radius - 3 and guid != my_guid:
			var c: Color = Color(1, 0.85, 0.3) if e.fields["type"] == Opcodes.ObjectType.OBJECT_CREATURE else UiTheme.faction_color(e.fields["faction"])
			draw_circle(center + rel, 2, c)
	draw_circle(center, 2.5, Color.WHITE)
	draw_string(get_theme_default_font(), Vector2(radius - 3, 11), "N", HORIZONTAL_ALIGNMENT_LEFT, -1, UiTheme.size("font"), UiTheme.color("gold"))


func _terrain_at(tx: int, ty: int) -> int:
	var size_c := TerrainData.CHUNK_SIZE
	var cx := floori(float(tx) / size_c)
	var cy := floori(float(ty) / size_c)
	var chunk: ChunkView = view.chunks.get("%d:%d" % [cx, cy])
	if chunk == null:
		return -1
	return TerrainData.corner(chunk.corners, tx - cx * size_c, ty - cy * size_c)
