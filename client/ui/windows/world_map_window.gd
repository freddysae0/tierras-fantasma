class_name WorldMapWindow
extends GameWindow
## Big map (M) drawn from the chunks the client already has: the ones loaded
## and the ones in the disk cache (places visited before). It never asks the
## server for unseen land, so the fog of war is real (17-mundo-zonas-y-viaje.md,
## R11). One pixel per tile; the player is the white dot.

const TILES_PER_PIXEL := 1
const MAP_SIZE := Vector2(420, 260)

var view: WorldView
var cache: ChunkCache
var player_position := Vector2.ZERO
var _canvas := Control.new()
var _texture: ImageTexture
var _origin := Vector2i.ZERO  # chunk coordinates of the image's top-left


func _init() -> void:
	super("MAP_TITLE", MAP_SIZE + Vector2(16, 40))
	name = "WorldMapWindow"


func _ready() -> void:
	super()
	_canvas.custom_minimum_size = MAP_SIZE
	_canvas.clip_contents = true
	_canvas.draw.connect(_draw_map)
	body.add_child(_canvas)


func _on_open() -> void:
	_build_texture()
	_canvas.queue_redraw()


func _process(_delta: float) -> void:
	if visible:
		_canvas.queue_redraw()


## Every chunk we know of on this map: loaded ones plus cached ones.
func known_chunks() -> Dictionary:
	var result := {}  # Vector2i -> corners
	if cache != null and view != null:
		var dir := cache.root.path_join(str(view.map_id))
		if DirAccess.dir_exists_absolute(dir):
			for file in DirAccess.get_files_at(dir):
				var parts := file.get_basename().split("_")
				if parts.size() == 2:
					var bytes := FileAccess.get_file_as_bytes(dir.path_join(file))
					var fields: Variant = PacketCodec.read_fields(Opcodes.SMSG_CHUNK_DATA, bytes)
					if fields != null:
						result[Vector2i(fields["cx"], fields["cy"])] = fields["corners"]
	if view != null:
		for key in view.chunks:
			var c: ChunkView = view.chunks[key]
			result[Vector2i(c.cx, c.cy)] = c.corners
	return result


func _build_texture() -> void:
	var chunks := known_chunks()
	if chunks.is_empty():
		_texture = null
		return
	var low := Vector2i(1 << 30, 1 << 30)
	var high := Vector2i(-(1 << 30), -(1 << 30))
	for at in chunks:
		low = low.min(at)
		high = high.max(at)
	_origin = low
	var px_per_chunk := TerrainData.CHUNK_SIZE / TILES_PER_PIXEL
	var image := Image.create((high.x - low.x + 1) * px_per_chunk, (high.y - low.y + 1) * px_per_chunk, false, Image.FORMAT_RGBA8)
	image.fill(Color(0, 0, 0, 0))
	for at in chunks:
		var corners: PackedByteArray = chunks[at]
		var base: Vector2i = (at - low) * px_per_chunk
		for y in px_per_chunk:
			for x in px_per_chunk:
				var t := TerrainData.corner(corners, x * TILES_PER_PIXEL, y * TILES_PER_PIXEL)
				image.set_pixel(base.x + x, base.y + y, TerrainData.color(t))
	_texture = ImageTexture.create_from_image(image)


func _draw_map() -> void:
	_canvas.draw_rect(Rect2(Vector2.ZERO, MAP_SIZE), Color(0, 0, 0, 0.6))
	if _texture == null:
		return
	# Centre the map on the player.
	var player_px := (player_position - Vector2(_origin * TerrainData.CHUNK_SIZE)) / TILES_PER_PIXEL
	var offset := (MAP_SIZE / 2 - player_px).round()
	_canvas.draw_texture(_texture, offset)
	if view != null:
		for guid in view.views:
			var e: EntityView = view.views[guid]
			var p := offset + (e.tile_position() - Vector2(_origin * TerrainData.CHUNK_SIZE)) / TILES_PER_PIXEL
			_canvas.draw_circle(p, 1.5, UiTheme.faction_color(e.fields["faction"]))
	_canvas.draw_circle(MAP_SIZE / 2, 3, Color.WHITE)
	_canvas.draw_string(get_theme_default_font(), Vector2(MAP_SIZE.x / 2 - 3, 12), "N", HORIZONTAL_ALIGNMENT_LEFT, -1, UiTheme.size("font"), UiTheme.color("gold"))
